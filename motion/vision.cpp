#include "vision.h"

// Otherwise the runtime would be loaded as the program starts, and a missing file would stop even plain video.
#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <numbers>
#include <stdexcept>

namespace molecam {
namespace {

constexpr float kPi = std::numbers::pi_v<float>;

Ort::Env& Environment() {
    static Ort::Env* env = [] {
#ifdef _WIN32
        _putenv_s("ORT_DISABLE_TELEMETRY", "1");
#else
        setenv("ORT_DISABLE_TELEMETRY", "1", 1);
#endif
        Ort::InitApi();
        auto* e = new Ort::Env(ORT_LOGGING_LEVEL_FATAL, "MoleCam");  // never destroyed: other threads may outlive main
        e->DisableTelemetryEvents();
        return e;
    }();
    return *env;
}

float Sigmoid(float v) { return 1 / (1 + std::exp(-std::clamp(v, -80.0f, 80.0f))); }

// The grid of places where the detectors look. `per_cell` boxes at each point of each grid.
std::vector<Box> Anchors(uint32_t input) {
    std::vector<Box> all;
    for (auto [stride, per_cell] : {std::pair{8u, 2}, {16u, 6}}) {
        const uint32_t n = input / stride;
        for (uint32_t y = 0; y < n; ++y)
            for (uint32_t x = 0; x < n; ++x)
                for (int i = 0; i < per_cell; ++i) all.push_back({(x + 0.5f) / n, (y + 0.5f) / n, 0, 0});
    }
    return all;
}

struct Found { Box box; std::array<Point, 7> points{}; float score = 0; };

// Reads a detector's output, then merges the many overlapping boxes it gives for each object.
std::vector<Found> Decode(const float* boxes, const float* scores, const std::vector<Box>& anchors, int points, float input, float least) {
    std::vector<Found> raw;
    const int stride = 4 + points * 2;
    for (size_t i = 0; i < anchors.size(); ++i) {
        const float score = Sigmoid(scores[i]);
        if (score < least) continue;
        const float* b = boxes + i * stride;
        Found f;
        f.score = score;
        const float w = b[2] / input, h = b[3] / input;
        f.box = {b[0] / input + anchors[i].x - w / 2, b[1] / input + anchors[i].y - h / 2, w, h};
        for (int p = 0; p < points; ++p) f.points[p] = {b[4 + p * 2] / input + anchors[i].x, b[5 + p * 2] / input + anchors[i].y};
        raw.push_back(f);
    }
    std::sort(raw.begin(), raw.end(), [](const Found& a, const Found& b) { return a.score > b.score; });
    std::vector<Found> out;
    std::vector<bool> used(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        if (used[i]) continue;
        Found sum{};
        float total = 0;
        for (size_t j = i; j < raw.size(); ++j) {
            if (used[j] || Overlap(raw[i].box, raw[j].box) < 0.3f) continue;
            used[j] = true;
            const float s = raw[j].score;
            total += s;
            sum.box.x += raw[j].box.x * s; sum.box.y += raw[j].box.y * s; sum.box.w += raw[j].box.w * s; sum.box.h += raw[j].box.h * s;
            for (int p = 0; p < points; ++p) sum.points[p] = sum.points[p] + raw[j].points[p] * s;
        }
        sum.box = {sum.box.x / total, sum.box.y / total, sum.box.w / total, sum.box.h / total};
        for (auto& p : sum.points) p = p * (1 / total);
        sum.score = raw[i].score;
        out.push_back(sum);
    }
    return out;
}

Point ToPicture(const Region& r, float u, float v) {  // u and v run 0..1 across the region
    const float x = (u - 0.5f) * r.w, y = (v - 0.5f) * r.h, c = std::cos(r.turn), s = std::sin(r.turn);
    return {r.centre.x + x * c - y * s, r.centre.y + x * s + y * c};
}

Region Whole(const Pyramid& p) {  // the whole picture in a square, with space above and below
    const float side = float(std::max(p.Width(), p.Height()));
    return {{p.Width() / 2.0f, p.Height() / 2.0f}, side, side, 0};
}

float Upright(Point from, Point to) {  // how far a hand is turned from fingers-up
    const float a = kPi / 2 - std::atan2(-(to.y - from.y), to.x - from.x);
    return a - 2 * kPi * std::floor((a + kPi) / (2 * kPi));
}

Region AroundPalm(const Found& f, const Region& whole) {
    const auto at = [&](Point p) { return ToPicture(whole, p.x, p.y); };
    const float turn = Upright(at(f.points[0]), at(f.points[2]));
    const float side = std::max(f.box.w, f.box.h) * whole.w;
    const Point c = at(f.box.Centre());
    // The model wants the fingers too: larger, and moved towards them.
    return {{c.x + std::sin(turn) * side * 0.5f, c.y - std::cos(turn) * side * 0.5f}, side * 2.6f, side * 2.6f, turn};
}

Region AroundHand(const Hand& hand) {
    const auto& p = hand.at;
    const float turn = Upright(p[Wrist], (p[IndexMiddle] + p[RingMiddle]) * 0.25f + p[MiddleMiddle] * 0.5f);
    const float c = std::cos(-turn), s = std::sin(-turn);
    Point low{1e9f, 1e9f}, high{-1e9f, -1e9f};
    for (int j : {0, 1, 2, 3, 5, 6, 9, 10, 13, 14, 17, 18}) {  // not the tips, which jump about
        const Point q{p[j].x * c - p[j].y * s, p[j].x * s + p[j].y * c};
        low = {std::min(low.x, q.x), std::min(low.y, q.y)};
        high = {std::max(high.x, q.x), std::max(high.y, q.y)};
    }
    const float side = std::max(high.x - low.x, high.y - low.y);
    const Point m = (low + high) * 0.5f + Point{0, -0.1f * side};
    return {{m.x * std::cos(turn) - m.y * std::sin(turn), m.x * std::sin(turn) + m.y * std::cos(turn)}, side * 2, side * 2, turn};
}

}  // namespace

// ---------------------------------------------------------------- Pyramid

void Pyramid::Build(const Frame& frame) {
    Level& top = levels_[0];
    top.w = frame.width; top.h = frame.height; top.cw = frame.width / 2; top.ch = frame.height / 2;
    top.y = frame.nv12.data();
    top.uv = top.y + size_t{top.w} * top.h;
    for (int i = 1; i < 4; ++i) {
        const Level& a = levels_[i - 1];
        Level& b = levels_[i];
        b.w = a.w / 2; b.h = a.h / 2; b.cw = a.cw / 2; b.ch = a.ch / 2;
        b.own_y.resize(size_t{b.w} * b.h);
        b.own_uv.resize(size_t{b.cw} * b.ch * 2);
        for (uint32_t y = 0; y < b.h; ++y) {
            const uint8_t *p = a.y + size_t{y} * 2 * a.w, *q = p + a.w;
            uint8_t* d = &b.own_y[size_t{y} * b.w];
            for (uint32_t x = 0; x < b.w; ++x) d[x] = uint8_t((p[2 * x] + p[2 * x + 1] + q[2 * x] + q[2 * x + 1] + 2) >> 2);
        }
        for (uint32_t y = 0; y < b.ch; ++y) {
            const uint8_t *p = a.uv + size_t{y} * 4 * a.cw, *q = p + size_t{a.cw} * 2;
            uint8_t* d = &b.own_uv[size_t{y} * 2 * b.cw];
            for (uint32_t x = 0; x < b.cw; ++x) {
                d[2 * x] = uint8_t((p[4 * x] + p[4 * x + 2] + q[4 * x] + q[4 * x + 2] + 2) >> 2);
                d[2 * x + 1] = uint8_t((p[4 * x + 1] + p[4 * x + 3] + q[4 * x + 1] + q[4 * x + 3] + 2) >> 2);
            }
        }
        b.y = b.own_y.data();
        b.uv = b.own_uv.data();
    }
}

// ---------------------------------------------------------------- Model

struct Model::Session {
    Ort::Session session{nullptr};
    std::vector<std::string> names;
    std::vector<const char*> in, out;
    std::vector<Ort::Value> results;
    std::vector<int64_t> shape;
};

Model::Model(const std::wstring& folder, const char* name) : session_(std::make_unique<Session>()) {
    Environment();  // starts the runtime
    Ort::SessionOptions how;
    how.SetIntraOpNumThreads(1);  // these are small; more threads cost more than they save
    how.SetInterOpNumThreads(1);
    how.SetGraphOptimizationLevel(ORT_ENABLE_ALL);
    how.SetLogSeverityLevel(4);
    const std::filesystem::path path = std::filesystem::path(folder) / (std::string(name) + ".onnx");
    session_->session = Ort::Session(Environment(), path.c_str(), how);
    Ort::AllocatorWithDefaultOptions memory;
    auto& s = *session_;
    s.names.push_back(s.session.GetInputNameAllocated(0, memory).get());
    for (size_t i = 0; i < s.session.GetOutputCount(); ++i) s.names.push_back(s.session.GetOutputNameAllocated(i, memory).get());
    s.in.push_back(s.names[0].c_str());
    for (size_t i = 1; i < s.names.size(); ++i) s.out.push_back(s.names[i].c_str());
    s.shape = s.session.GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
    s.shape[0] = 1;
    h_ = uint32_t(s.shape[1]);
    w_ = uint32_t(s.shape[2]);
    input_.resize(size_t{w_} * h_ * 3);
}

Model::~Model() = default;

const std::vector<const float*>& Model::Run(const Pyramid& picture, const Region& r, float low, float high) {
    // Start from the size that is at most twice what is needed, so that no detail is stepped over.
    int level = 0;
    for (float step = r.w / float(w_); step > 2 && level < 3; step /= 2) ++level;
    const Pyramid::Level& p = picture.At(level);
    const float kx = float(p.w) / picture.Width(), ky = float(p.h) / picture.Height();
    const Point o = ToPicture(r, 0.5f / w_, 0.5f / h_), across = (ToPicture(r, 1, 0) - ToPicture(r, 0, 0)) * (1.0f / w_),
                down = (ToPicture(r, 0, 1) - ToPicture(r, 0, 0)) * (1.0f / h_);
    const float scale = (high - low) / 255, zero = low;
    float* out = input_.data();
    for (uint32_t y = 0; y < h_; ++y) {
        for (uint32_t x = 0; x < w_; ++x, out += 3) {
            const float px = (o.x + across.x * x + down.x * y) * kx - 0.5f, py = (o.y + across.y * x + down.y * y) * ky - 0.5f;
            if (px < -0.5f || py < -0.5f || px > p.w - 0.5f || py > p.h - 0.5f) { out[0] = out[1] = out[2] = zero; continue; }
            const float cx = std::clamp(px, 0.0f, p.w - 1.001f), cy = std::clamp(py, 0.0f, p.h - 1.001f);
            const uint32_t ix = uint32_t(cx), iy = uint32_t(cy);
            const float fx = cx - ix, fy = cy - iy;
            const uint8_t* a = p.y + size_t{iy} * p.w + ix;
            const float l = (a[0] * (1 - fx) + a[1] * fx) * (1 - fy) + (a[p.w] * (1 - fx) + a[p.w + 1] * fx) * fy;
            const uint8_t* c = p.uv + size_t{std::min(iy / 2, p.ch - 1)} * p.cw * 2 + std::min(ix / 2, p.cw - 1) * 2;
            const float Y = (l - 16) * 1.1644f, u = float(c[0]) - 128, v = float(c[1]) - 128;
            out[0] = std::clamp(Y + 1.7927f * v, 0.0f, 255.0f) * scale + low;
            out[1] = std::clamp(Y - 0.2132f * u - 0.5329f * v, 0.0f, 255.0f) * scale + low;
            out[2] = std::clamp(Y + 2.1124f * u, 0.0f, 255.0f) * scale + low;
        }
    }
    auto& s = *session_;
    static const auto memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    const auto input = Ort::Value::CreateTensor<float>(memory, input_.data(), input_.size(), s.shape.data(), s.shape.size());
    s.results = s.session.Run(Ort::RunOptions{nullptr}, s.in.data(), &input, 1, s.out.data(), s.out.size());
    outputs_.clear();
    for (auto& v : s.results) outputs_.push_back(v.GetTensorData<float>());
    return outputs_;
}

// ---------------------------------------------------------------- Hands

HandFinder::HandFinder(const std::wstring& models) : palm_(models, "palm"), hand_(models, "hand"), anchors_(Anchors(192)) {}

std::vector<HandFinder::Palm> HandFinder::Palms(const Pyramid& picture, const Region& look) {
    const auto& out = palm_.Run(picture, look, 0, 1);
    std::vector<Palm> palms;
    for (const Found& f : Decode(out[0], out[1], anchors_, 7, 192, 0.5f)) {
        const Point c = f.box.Centre();
        palms.push_back({AroundPalm(f, look), ToPicture(look, c.x, c.y), std::max(f.box.w, f.box.h) * look.w});
    }
    return palms;
}

bool HandFinder::Read(const Pyramid& picture, const Region& region, Hand& hand) {
    const auto& out = hand_.Run(picture, region, 0, 1);
    hand.score = out[1][0];
    for (int i = 0; i < 21; ++i) hand.at[i] = ToPicture(region, out[0][i * 3] / 224, out[0][i * 3 + 1] / 224);
    return hand.score > 0.5f;
}

std::vector<Hand> HandFinder::Find(const Pyramid& picture, double now) {
    // The same hand found twice, not two hands side by side: in a heart they touch, and what is around them overlaps a great deal.
    const auto same = [](const Hand& a, const Hand& b) {
        float apart = 0;
        for (int i = 0; i < 21; ++i) apart += Distance(a.at[i], b.at[i]) / 21;
        const float size = std::max(a.Size(), b.Size());
        return apart < 0.45f * size || Distance(a.Palm(), b.Palm()) < 0.35f * size;
    };
    std::vector<Track> kept;
    const auto keep = [&](const Region& region, const Track* before) {
        Track t;
        if (!Read(picture, region, t.hand)) return;
        t.region = AroundHand(t.hand);
        if (t.region.w < 20 || t.region.w > 2.5f * picture.Width()) return;
        for (const Track& k : kept) if (same(k.hand, t.hand)) return;
        t.seen = now;
        if (before && now > before->seen) {
            // Steady when still, quick when moving (the "one euro" filter).
            const float dt = float(now - before->seen), size = t.hand.Size();
            const auto blend = [&](float hz) { return 1 / (1 + 1 / (2 * kPi * hz * dt)); };
            for (int i = 0; i < 21; ++i) {
                const Point move = (t.hand.at[i] - before->hand.at[i]) * (1 / dt);
                t.speed[i] = before->speed[i] + (move - before->speed[i]) * blend(1.0f);
                const float a = blend(1.5f + 4.0f * Length(t.speed[i]) / size);
                t.hand.at[i] = before->hand.at[i] + (t.hand.at[i] - before->hand.at[i]) * a;
            }
        }
        kept.push_back(t);
    };
    for (const Track& t : tracks_) keep(t.region, &t);
    // Looking for new hands is the slow part, so with one or none in view do it only every few pictures. The model sees only 192
    // points across, so between looks at the whole picture there is a closer one, around the hand already found or the middle.
    since_search_ = kept.size() < tracks_.size() ? 0 : (since_search_ + 1) % 3;
    if (kept.size() < 2 && since_search_ != 1) {
        Region look = Whole(picture);
        if (since_search_ == 2) {
            const float side = float(std::min(picture.Width(), picture.Height())), half = side / 2;
            look = {{picture.Width() / 2.0f, picture.Height() / 2.0f}, side, side, 0};
            if (!kept.empty()) look.centre.x = std::clamp(kept[0].hand.Palm().x, half, picture.Width() - half);
        }
        for (const Palm& p : Palms(picture, look)) {
            if (kept.size() >= 2) break;
            bool known = false;
            for (const Track& k : kept) known |= Distance(k.hand.Palm(), p.at) < 0.4f * std::max(k.hand.Size(), p.size);
            if (!known) keep(p.region, nullptr);
        }
    }
    tracks_ = std::move(kept);
    std::vector<Hand> hands;
    for (const Track& t : tracks_) hands.push_back(t.hand);
    return hands;
}

// ---------------------------------------------------------------- Face

FaceFinder::FaceFinder(const std::wstring& models) : face_(models, "face"), anchors_(Anchors(128)) {}

std::optional<Face> FaceFinder::Find(const Pyramid& picture, float focus) {
    // The model sees only 128 points across, so do not spend them on empty space.
    const float side = float(std::min(picture.Width(), picture.Height())), half = side / 2;
    const Region whole{{std::clamp(focus, half, picture.Width() - half), picture.Height() / 2.0f}, side, side, 0};
    const auto& out = face_.Run(picture, whole, -1, 1);
    std::optional<Face> best;
    for (const Found& f : Decode(out[0], out[1], anchors_, 6, 128, 0.5f)) {
        if (best && best->box.w * best->box.h >= f.box.w * f.box.h * whole.w * whole.h) continue;
        const auto at = [&](Point p) { return ToPicture(whole, p.x, p.y); };
        Face face;
        const Point corner = at({f.box.x, f.box.y});
        face.box = {corner.x, corner.y, f.box.w * whole.w, f.box.h * whole.h};
        for (int i = 0; i < 2; ++i) { face.eye[i] = at(f.points[i]); face.ear[i] = at(f.points[4 + i]); }
        if (face.eye[0].x > face.eye[1].x) { std::swap(face.eye[0], face.eye[1]); std::swap(face.ear[0], face.ear[1]); }
        face.nose = at(f.points[2]);
        face.mouth = at(f.points[3]);
        face.score = f.score;
        best = face;
    }
    return best;
}

// ---------------------------------------------------------------- Person

float Mask::Share() const {
    size_t n = 0;
    for (uint8_t v : at) n += v > 127;
    return at.empty() ? 0 : float(n) / at.size();
}

PersonFinder::PersonFinder(const std::wstring& models) : person_(models, "person") {}

void PersonFinder::Find(const Pyramid& picture, Mask& mask) {
    const Region all{{picture.Width() / 2.0f, picture.Height() / 2.0f}, float(picture.Width()), float(picture.Height()), 0};
    const float* out = person_.Run(picture, all, 0, 1)[0];
    mask.w = person_.Width();
    mask.h = person_.Height();
    mask.at.resize(size_t{mask.w} * mask.h);
    for (size_t i = 0; i < mask.at.size(); ++i) mask.at[i] = uint8_t(std::clamp(out[i], 0.0f, 1.0f) * 255 + 0.5f);
}

// ---------------------------------------------------------------- Room

struct RoomPainter::Inside {
    std::filesystem::path file;
    Ort::RunOptions run{nullptr};
    std::atomic<bool> stop{false};
};

RoomPainter::RoomPainter(const std::wstring& models) : inside_(std::make_unique<Inside>()) {
    Environment();  // starts the runtime
    inside_->file = std::filesystem::path(models) / "room.onnx";
    if (!std::filesystem::exists(inside_->file)) throw std::runtime_error("room.onnx is missing");
    inside_->run = Ort::RunOptions();
}

RoomPainter::~RoomPainter() = default;

void RoomPainter::Stop() {
    inside_->stop = true;
    try { inside_->run.SetTerminate(); } catch (const std::exception&) {}
}

bool RoomPainter::Paint(std::vector<float>& picture, std::vector<float>& hole, std::vector<float>& filled) {
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);  // the call comes first
#endif
    try {
        Ort::SessionOptions how;
        how.SetIntraOpNumThreads(1);
        how.SetInterOpNumThreads(1);
        how.SetGraphOptimizationLevel(ORT_ENABLE_ALL);
        how.SetLogSeverityLevel(4);
        how.DisableCpuMemArena();  // give the memory back at once
        Ort::Session session(Environment(), inside_->file.c_str(), how);
        if (inside_->stop) return false;
        const auto memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        const int64_t a[] = {1, 3, kHeight, kWidth}, b[] = {1, 1, kHeight, kWidth};
        const Ort::Value in[] = {Ort::Value::CreateTensor<float>(memory, picture.data(), picture.size(), a, 4), Ort::Value::CreateTensor<float>(memory, hole.data(), hole.size(), b, 4)};
        const char *names[] = {"picture", "hole"}, *out[] = {"filled"};
        const auto got = session.Run(inside_->run, names, in, 2, out, 1);
        const float* p = got[0].GetTensorData<float>();
        filled.assign(p, p + picture.size());
        return true;
    } catch (const std::exception&) { return false; }
}

}  // namespace molecam
