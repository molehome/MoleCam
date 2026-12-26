#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "image.h"
#include "stamp.h"

using namespace molecam;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

static Frame Solid(uint32_t w, uint32_t h, uint8_t y, uint8_t u, uint8_t v) {
    Frame f; f.width = w; f.height = h; f.nv12.assign(Nv12Size(w, h), y);
    for (size_t i = size_t{w} * h; i < f.nv12.size(); i += 2) { f.nv12[i] = u; f.nv12[i + 1] = v; }
    return f;
}

static void Headers() {
    Header h; h.kind = Kind::Frame; h.width = 1920; h.height = 1080; h.payload = 1920 * 1080 * 3 / 2;
    CHECK(Valid(h));
    auto bad = [&](auto change) { Header b = h; change(b); CHECK(!Valid(b)); };
    bad([](Header& b) { b.magic = 0; });
    bad([](Header& b) { b.version = 2; });
    bad([](Header& b) { b.payload += 1; });
    bad([](Header& b) { b.width = 1921; });
    bad([](Header& b) { b.width = 0xFFFFFFFE; b.height = 0xFFFFFFFE; });
    bad([](Header& b) { b.height = 0; b.payload = 0; });
    bad([](Header& b) { b.kind = Kind(9); });
    Header s; s.status = Status::Paused; CHECK(Valid(s));
    s.status = Status(99); CHECK(!Valid(s));
}

// Every byte outside the picture must survive, for all sizes and padded rows.
static void Sizes() {
    const uint32_t sizes[][2] = {{1920,1080},{1280,720},{640,480},{640,360},{18,16},{3840,2160}};
    for (auto& s : sizes) for (auto& d : sizes) {
        const Frame src = Solid(s[0], s[1], 100, 60, 200);
        const uint32_t w = d[0], h = d[1]; const ptrdiff_t pitch = w + 48;
        std::vector<uint8_t> out(size_t(pitch) * h * 3 / 2 + 64, 7);
        WriteNv12(src, {out.data(), pitch, w, h});
        bool padding = true;
        for (uint32_t y = 0; y < h * 3 / 2; ++y) for (uint32_t x = w; x < pitch; ++x) padding &= out[size_t(y) * pitch + x] == 7;
        for (size_t i = size_t(pitch) * h * 3 / 2; i < out.size(); ++i) padding &= out[i] == 7;
        CHECK(padding);
        CHECK(out[size_t(h / 2) * pitch + w / 2] == 100);
        const size_t c = size_t(h + h / 4) * pitch + (w / 2 & ~1u);
        CHECK(out[c] == 60 && out[c + 1] == 200);

        const ptrdiff_t wide = w * 2 + 16;
        std::vector<uint8_t> yuy(size_t(wide) * h, 7);
        WriteYuy2(src, {yuy.data(), wide, w, h});
        const uint8_t* p = &yuy[size_t(h / 2) * wide + (w / 4) * 4];
        CHECK(p[0] == 100 && p[1] == 60 && p[2] == 100 && p[3] == 200);
        CHECK(yuy[w * 2] == 7);
    }
}

static void Bars() {
    std::vector<uint8_t> out(Nv12Size(640, 480));
    WriteNv12(Solid(1920, 1080, 200, 90, 90), {out.data(), 640, 640, 480});
    CHECK(out[640 * 10 + 320] == 16);      // bar above
    CHECK(out[640 * 470 + 320] == 16);     // and below
    CHECK(out[640 * 240 + 320] == 200);
    WriteNv12(Frame{}, {out.data(), 640, 640, 480});  // nothing to show is black, not a crash
    CHECK(out[640 * 240 + 320] == 16 && out[640 * 480] == 128);
}

static void Unpack() {
    std::vector<uint8_t> in(1920 * 1088 * 3 / 2, 50), out;
    std::fill(in.begin() + 1920 * 1088, in.end(), uint8_t(99));
    CHECK(UnpackNv12(in.data(), in.size(), 1920, 1080, out));
    CHECK(out.size() == Nv12Size(1920, 1080) && out[1920 * 1080 - 1] == 50 && out[1920 * 1080] == 99 && out.back() == 99);
    CHECK(!UnpackNv12(in.data(), 100, 1920, 1080, out));
}

static void Modes() {
    const int best = ScoreMode(1920, 1080, 30, true);
    CHECK(best > ScoreMode(1920, 1080, 30, false));
    CHECK(best > ScoreMode(3840, 2160, 30, true));
    CHECK(best > ScoreMode(1920, 1080, 60, true));
    CHECK(ScoreMode(1920, 1080, 30, false) > ScoreMode(1920, 1080, 5, true));
    CHECK(ScoreMode(1280, 720, 30, true) > ScoreMode(1920, 1080, 10, true));
    CHECK(ScoreMode(1280, 720, 30, true) > ScoreMode(640, 480, 30, true));
    CHECK(ScoreMode(1920, 1080, 0, true) < 0);
}

static void Cards(const char* folder) {
    for (uint32_t i = 1; i <= uint32_t(Status::NoBlur); ++i) {
        for (auto [w, h] : {std::pair{1920u, 1080u}, {640u, 480u}, {16u, 16u}}) {
            const Frame f = DrawCard(Status(i), w, h);
            CHECK(f.nv12.size() == Nv12Size(w, h));
            size_t bright = 0; for (size_t p = 0; p < size_t{w} * h; ++p) bright += f.nv12[p] == 225;
            CHECK(Status(i) == Status::Starting ? size_t(std::count(f.nv12.begin(), f.nv12.begin() + size_t{w} * h, 16)) == size_t{w} * h : bright > 0);
            if (folder && w == 640) {
                std::ofstream o(std::string(folder) + "/card" + std::to_string(i) + ".nv12", std::ios::binary);
                o.write(reinterpret_cast<const char*>(f.nv12.data()), std::streamsize(f.nv12.size()));
            }
        }
    }
    Frame a, b; DrawPattern(a, 1280, 720, 1); DrawPattern(b, 1280, 720, 2);
    CHECK(a.nv12 != b.nv12);
}

static void Stamps() {
    Frame f; DrawPattern(f, 1920, 1080, 1);
    std::vector<uint8_t> small(Nv12Size(1280, 720));
    for (uint32_t v : {0u, 1u, 0x8000u, 0xFFFFu, 0x5A3Cu}) {
        uint16_t got = 0;
        WriteStamp(f.nv12.data(), 1920, 1080, uint16_t(v));
        CHECK(ReadStamp(f.nv12.data(), 1920, 0, 1920, 1080, got) && got == v);
        WriteNv12(f, {small.data(), 1280, 1280, 720});
        CHECK(ReadStamp(small.data(), 1280, 0, 1280, 720, got) && got == v);
    }
}

int main(int argc, char** argv) {
    Headers(); Sizes(); Bars(); Unpack(); Modes(); Stamps(); Cards(nullptr);
    if (argc > 1) {  // the pictures' folder, and perhaps one to write the cards to
        const Frame plain = DrawCard(Status::Paused, 1280, 720), black = DrawCard(Status::Starting, 1280, 720);
        UseCardPicture("nowhere"); CHECK(DrawCard(Status::Paused, 1280, 720).nv12 == plain.nv12);
        UseCardPicture(argv[1]); CHECK(DrawCard(Status::Paused, 1280, 720).nv12 != plain.nv12);
        CHECK(DrawCard(Status::Starting, 1280, 720).nv12 == black.nv12);
        Cards(argc > 2 ? argv[2] : nullptr);
        std::vector<Frame> all;
        for (uint32_t i = 1; i <= uint32_t(Status::NoBlur); ++i) all.push_back(DrawCard(Status(i), 1920, 1080));
        for (size_t i = 0; i < all.size(); ++i) for (size_t j = 0; j < i; ++j) {  // tests tell them apart by one row
            const auto row = [&](size_t k) { return all[k].nv12.begin() + 1920 * ptrdiff_t(CardRow(1080)); };
            CHECK(!std::equal(row(i), row(i) + 1920, row(j)) || CardText(Status(i + 1)) == std::string(CardText(Status(j + 1))));
        }
    }
    std::printf(failures ? "%d checks failed\n" : "All image tests passed\n", failures);
    return failures != 0;
}
