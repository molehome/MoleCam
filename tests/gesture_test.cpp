// Acts gestures out, using real hands measured from photographs, and checks that only the meant ones count.
#include <cstdio>

#include "gestures.h"

using namespace molecam;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

using Points = std::array<Point, 21>;
static const Points kFist = {{{178,227},{220,200},{254,158},{242,119},{203,112},{213,113},{224,79},{224,122},{217,131},{182,118},{193,88},{199,137},{189,139},{154,126},{163,95},{173,140},{164,147},{123,136},{137,113},{148,142},{141,151}}};
static const Points kOpen = {{{139,357},{208,335},{256,290},{292,239},{325,205},{216,215},{243,139},{253,91},{259,53},{172,204},{182,117},{185,62},{185,20},{134,207},{127,130},{124,80},{122,40},{102,220},{87,161},{78,123},{72,89}}};
static const Points kPoint = {{{171,280},{195,250},{208,211},{188,190},{160,186},{169,168},{172,125},{173,98},{171,74},{141,180},{151,159},{164,196},{160,209},{120,196},{130,183},{146,216},{141,224},{101,217},{111,203},{128,222},{125,231}}};
static const Points kVictory = {{{179,289},{207,256},{214,213},{178,192},{143,185},{190,164},{197,119},{199,90},{200,63},{159,167},{151,115},{145,81},{140,51},{135,183},{127,161},{143,191},{153,215},{113,206},{107,182},{124,202},{135,222}}};
static const Points kThumb = {{{250,268},{248,220},{224,174},{195,141},{185,109},{157,198},{131,198},{169,207},{181,208},{153,229},{133,230},{179,236},{176,230},{150,257},{134,259},{173,261},{169,253},{148,284},{138,286},{166,283},{169,278}}};
static const Points kCrossedArms = {{{215,365},{218,353},{227,339},{239,331},{250,326},{225,336},{241,318},{252,308},{261,300},{227,340},{248,323},{264,315},{276,309},{231,348},{251,333},{266,325},{279,320},{236,357},{252,347},{263,341},{273,337}}};

// Moved so that its palm is at (x, y), scaled so that the palm is `size` long, and mirrored for the other hand.
static Hand Make(const Points& from, float x, float y, float size = 90, bool mirror = false) {
    Hand h;
    h.at = from;
    const float k = size / h.Size();
    const Point c = h.Palm();
    for (Point& p : h.at) p = {x + (p.x - c.x) * k * (mirror ? -1 : 1), y + (p.y - c.y) * k};
    h.score = 1;
    return h;
}
static void Shift(Hand& h, Point by) { for (Point& p : h.at) p = p + by; }

static Face Someone() {
    Face f;
    f.box = {540, 200, 200, 200};
    f.eye[0] = {595, 260}; f.eye[1] = {685, 260};
    f.ear[0] = {545, 275}; f.ear[1] = {735, 275};
    f.nose = {640, 310}; f.mouth = {640, 350};
    return f;
}
// The V-sign with its fingers closed, and its tips put where they are wanted.
static Hand Salute(Point tips) {
    Hand h = Make(kVictory, 800, 400);
    for (int j = 0; j < 4; ++j) h.at[MiddleKnuckle + j].x = h.at[IndexKnuckle + j].x - 14;
    Shift(h, tips - (h.at[IndexTip] + h.at[MiddleTip]) * 0.5f);
    return h;
}
static Hand Pinch(float x, float y, bool mirror) {
    Hand h = Make(kOpen, x, y, 90, mirror);
    const Point meet = (h.at[ThumbMiddle] + h.at[IndexTop]) * 0.5f;
    h.at[IndexTop] = (h.at[IndexMiddle] + meet) * 0.5f;
    h.at[IndexTip] = meet;
    h.at[ThumbTip] = meet + Point{4, 4};
    return h;
}
static std::vector<Hand> Heart() {
    Hand a = Make(kOpen, 560, 400), b = Make(kOpen, 720, 400, 90, true);
    a.at[IndexTip] = {632, 350}; b.at[IndexTip] = {648, 350};
    a.at[ThumbTip] = {634, 430}; b.at[ThumbTip] = {646, 430};
    return {a, b};
}

struct Actor {
    GestureReader reader;
    double t = 100;
    int count[kGestures] = {};
    Read last;
    Allowed allowed;
    void For(double seconds, const std::vector<Hand>& hands, std::optional<Face> face = Someone(), Point speed = {}) {
        std::vector<Hand> h = hands;
        for (double end = t + seconds; t < end; t += 1.0 / 30) {
            last = reader.Update(h, face, t, allowed);
            ++count[int(last.fired)];
            for (Hand& x : h) Shift(x, speed * (1.0f / 30));
        }
    }
    int All() const { return count[1] + count[2] + count[3] + count[4]; }
    int parties = 0;  // rounds of applause
    // Hands `wide` palms apart that swing in to `closest` and out again. Closer than `lost` one hides the other; `none`: both are lost.
    void Clap(int times, double each, float wide = 2, float closest = 0.3f, float lost = 0.6f, bool none = false, double rate = 30) {
        for (double from = t; t < from + times * each; t += 1 / rate) {
            const float gap = closest + (wide - closest) * float(1 + std::cos((t - from) / each * 6.2832)) / 2;
            std::vector<Hand> h{Make(kOpen, 640 - gap * 45, 450)};
            if (gap >= lost) h.push_back(Make(kOpen, 640 + gap * 45, 450, 90, true));
            else if (none) h.clear();
            last = reader.Update(h, Someone(), t, allowed);
            ++count[int(last.fired)];
            parties += last.fired == Gesture::Applause && !last.more;
            if (last.fired == Gesture::Applause) CHECK(Distance(last.where, {640, 450}) < 90);
        }
    }
};

int main() {
    const Point temple{712, 235};
    { Actor a; a.For(2, {Salute(temple)}); CHECK(a.count[int(Gesture::Vanish)] == 1 && a.All() == 1); }  // once, however long it is held
    { Actor a; a.For(0.35, {Salute(temple)}); a.For(1, {}); CHECK(a.All() == 0); }                        // too short
    { Actor a; a.For(1, {Salute(temple)}); a.For(1, {}); a.For(1, {Salute(temple)}); CHECK(a.count[1] == 2); }
    { Actor a; a.For(0.3, {Salute(temple)}); a.For(0.1, {}); a.For(0.3, {Salute(temple)}); CHECK(a.count[1] == 1); }  // a flicker is forgiven
    { Actor a; a.For(0.2, {}, Someone()); a.For(0.8, {Salute(temple)}, std::nullopt); CHECK(a.count[1] == 1); }       // the hand hides the face
    { Actor a; a.For(2, {Salute(temple)}, std::nullopt); CHECK(a.All() == 0); }                            // nobody there
    { Actor a; a.For(2, {Salute({640, 360})}); CHECK(a.All() == 0); }                                      // fingers on the lips
    { Actor a; a.For(2, {Salute({950, 300})}); CHECK(a.All() == 0); }                                      // away from the head
    // Fingers a little apart count too: that is how people really do it. So a V-sign counts at the temple, but not beside the head.
    { Actor a; Hand v = Make(kVictory, 800, 400); Shift(v, temple - (v.at[IndexTip] + v.at[MiddleTip]) * 0.5f); a.For(2, {v}); CHECK(a.count[1] == 1 && a.All() == 1); }
    { Actor a; Hand v = Make(kVictory, 800, 400); Shift(v, Point{850, 235} - (v.at[IndexTip] + v.at[MiddleTip]) * 0.5f); a.For(2, {v}); CHECK(a.All() == 0); }

    { Actor a; a.For(3, {Make(kOpen, 900, 400)}); CHECK(a.All() == 0); }  // an open hand means nothing
    { Actor a; for (int i = 0; i < 8; ++i) a.For(0.3, {Make(kOpen, i % 2 ? 960.f : 840.f, 400)}, Someone(), {i % 2 ? -400.f : 400.f, 0}); CHECK(a.All() == 0); }  // a wave
    { Actor a; a.For(3, {Make(kOpen, 400, 400), Make(kOpen, 900, 400, 90, true)}); CHECK(a.All() == 0); }  // talking with both hands

    { Actor a; a.For(3, {Make(kCrossedArms, 700, 640, 60)}); a.For(3, {Make(kCrossedArms, 700, 420, 60)}); CHECK(a.All() == 0); }  // a hand on a crossed arm
    { Actor a; a.For(3, {Make(kOpen, 900, 690)}); CHECK(a.All() == 0); }  // an open hand, but down on the desk
    { Actor a; a.For(2, {Make(kThumb, 900, 400)}); CHECK(a.count[int(Gesture::Confetti)] == 1 && a.All() == 1); }
    { Actor a; Hand down = Make(kThumb, 900, 400); for (Point& p : down.at) p.y = 800 - p.y; a.For(2, {down}); CHECK(a.All() == 0); }  // thumb down
    for (const Points* p : {&kFist, &kPoint, &kVictory})
        for (float size : {50.f, 90.f, 180.f}) { Actor a; a.For(3, {Make(*p, 900, 400, size)}); a.For(3, {Make(*p, 400, 400, size), Make(*p, 900, 400, size, true)}); CHECK(a.All() == 0 && !a.last.zooming); }

    { Actor a; a.For(2, Heart()); CHECK(a.count[int(Gesture::Hearts)] == 1 && a.All() == 1 && !a.last.zooming); }
    { Actor a; auto h = Heart(); for (Hand& x : h) x.at[IndexMiddle].y = x.at[IndexTip].y + 60; a.For(2, h); CHECK(a.All() == 0); }  // hands in prayer
    { Actor a; Hand h = Make(kThumb, 900, 400); const Point c = h.at[ThumbKnuckle]; for (int j : {ThumbMiddle, ThumbTip}) { const Point d = h.at[j] - c; h.at[j] = c + Point{d.x * 0.88f + d.y * 0.47f, d.y * 0.88f - d.x * 0.47f}; } a.For(2, {h}); CHECK(a.count[int(Gesture::Confetti)] == 1); }  // leaning

    // Clapping: quick and slow, seen all the way, or with one hand or both lost as they meet, and with few pictures a second.
    for (double each : {0.22, 0.33, 0.5, 0.7})
        for (float lost : {0.0f, 0.6f, 1.2f})
            for (bool none : {false, true})
                for (double rate : {15.0, 30.0}) {
                    Actor a;
                    a.Clap(9, each, 2, 0.3f, lost, none, rate);
                    const int claps = a.count[int(Gesture::Applause)];
                    // With both hands gone for most of each quick clap there is little to go by, so then a few may be missed.
                    if (none && rate * each < (lost > 1 ? 7 : 5)) CHECK(a.parties <= 1 && a.All() == claps);
                    else CHECK(a.parties == 1 && claps >= 5 && claps <= 7 && a.All() == claps && !a.last.zooming);
                }
    { Actor a; a.Clap(2, 0.33); a.For(1.5, {}); a.Clap(2, 0.33); CHECK(a.All() == 0); }        // twice is not applause
    { Actor a; a.Clap(5, 1.2); CHECK(a.All() == 0); }                                          // nor is this slow
    { Actor a; a.Clap(5, 0.33); a.For(2, {}); a.Clap(5, 0.33); CHECK(a.parties == 2); }        // two rounds of it
    { Actor a; a.Clap(12, 0.33, 0.6f, 0.25f, 0); CHECK(a.All() == 0); }                        // rubbing hands
    { Actor a; a.Clap(12, 0.33, 3.5f, 1.5f, 0); CHECK(a.All() == 0); }                         // talking with hands that never meet
    { Actor a; for (int i = 0; i < 10; ++i) { a.For(0.2, {Make(kOpen, 570, 450), Make(kOpen, 700, 450, 90, true)}); a.For(0.15, {Make(kOpen, 570, 450)}); } CHECK(a.All() == 0); }  // one hand comes and goes
    { Actor a; for (int i = 0; i < 10; ++i) { a.For(0.2, {Make(kOpen, 570, 450), Make(kOpen, 700, 450, 90, true)}); a.For(0.15, {}); } CHECK(a.All() == 0); }  // and both do
    { Actor a; a.For(4, {Make(kOpen, 620, 450), Make(kOpen, 660, 450, 90, true)}); CHECK(a.All() == 0); }  // palms together, still

    {   // pinch with both hands, pull apart to twice the distance, let go
        Actor a;
        a.For(0.5, {Pinch(500, 400, false), Pinch(780, 400, true)});
        CHECK(a.last.zooming && std::abs(a.last.stretch - 1) < 0.02f);
        a.For(0.5, {Pinch(360, 400, false), Pinch(920, 400, true)});
        CHECK(a.last.zooming && a.last.stretch > 1.5f && a.last.stretch < 4);
        a.For(0.5, {Make(kOpen, 360, 400), Make(kOpen, 920, 400, 90, true)});
        CHECK(!a.last.zooming && a.All() == 0);
    }
    { Actor a; a.For(1, {Pinch(500, 400, false)}); CHECK(!a.last.zooming); }  // one hand is not enough
    {
        Actor a;
        a.allowed = {false, false, false, false, false};
        a.Clap(8, 0.33);
        a.For(2, {Salute(temple)}); a.For(3, {Make(kOpen, 900, 400)}); a.For(2, {Make(kThumb, 900, 400)}); a.For(2, Heart());
        a.For(1, {Pinch(500, 400, false), Pinch(780, 400, true)});
        CHECK(a.All() == 0 && !a.last.zooming);
    }
    std::printf(failures ? "%d checks failed\n" : "All gesture tests passed\n", failures);
    return failures != 0;
}
