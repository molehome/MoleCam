// Runs the real models on known photographs, then the whole chain of effects.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <numeric>
#include <thread>

#include "motion.h"
#include "picture.h"

using namespace molecam;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

static double Rough(const Frame& f, uint32_t x0, uint32_t y0, uint32_t n) {  // how sharp a patch is
    double d = 0;
    for (uint32_t y = y0; y < y0 + n; ++y) for (uint32_t x = x0; x + 1 < x0 + n; ++x) d += std::abs(int(f.nv12[size_t{y} * f.width + x]) - f.nv12[size_t{y} * f.width + x + 1]);
    return d / (n * n);
}
static bool Black(const Frame& f) {
    const size_t luma = size_t{f.width} * f.height;
    for (size_t i = 0; i < f.nv12.size(); ++i) if (f.nv12[i] != (i < luma ? 16 : 128)) return false;
    return true;
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) return 2;
    const std::string m = argv[1], pictures = argv[2];
    const std::wstring models(m.begin(), m.end());
    const Frame thumb = Picture(pictures, "thumb_up"), fist = Picture(pictures, "fist"), hands = Picture(pictures, "left_hands"), portrait = Picture(pictures, "woman_hands");

    std::printf("What the models see\n");
    {
        HandFinder find(models);
        FaceFinder faces(models);
        PersonFinder people(models);
        const auto look = [&](const Frame& f, size_t count, Gesture want) {
            Pyramid p;
            p.Build(f);
            find.Reset();
            std::vector<Hand> found;
            for (int i = 0; i < 6; ++i) found = find.Find(p, i / 30.0);
            Point where;
            CHECK(found.size() == count);
            CHECK(Pose(found, faces.Find(p, 640), where) == want);
        };
        {   // two hands side by side, as in a heart, are two hands and not one
            Frame pair;
            pair.width = fist.width * 2; pair.height = fist.height;
            pair.nv12.assign(Nv12Size(pair.width, pair.height), 128);
            const uint32_t cut = 80, w = fist.width - cut;  // little room between them
            pair.width = w * 2;
            pair.nv12.resize(Nv12Size(pair.width, pair.height));
            for (uint32_t y = 0; y < fist.height; ++y)
                for (uint32_t x = 0; x < w; ++x) pair.nv12[size_t{y} * pair.width + x] = pair.nv12[size_t{y} * pair.width + pair.width - 1 - x] = fist.nv12[size_t{y} * fist.width + x];
            const size_t from = size_t{fist.width} * fist.height, to = size_t{pair.width} * pair.height;
            for (uint32_t y = 0; y < fist.height / 2; ++y)
                for (uint32_t x = 0; x < w; x += 2)
                    for (uint32_t c = 0; c < 2; ++c) pair.nv12[to + size_t{y} * pair.width + x + c] = pair.nv12[to + size_t{y} * pair.width + pair.width - 2 - x + c] = fist.nv12[from + size_t{y} * fist.width + x + c];
            Pyramid p;
            const Frame both = InRoom(pair, 1280, 720);
            p.Build(both);
            find.Reset();
            size_t most = 0;
            for (int i = 0; i < 14; ++i) most = find.Find(p, i / 30.0).size();
            CHECK(most == 2);
        }
        const Frame room = InRoom({}, 1280, 720);
        look(InRoom(thumb, 1280, 720), 1, Gesture::Confetti);
        look(InRoom(thumb, 1920, 1080), 1, Gesture::Confetti);
        look(InRoom(fist, 1280, 720), 1, Gesture::None);
        look(InRoom(hands, 1280, 720), 2, Gesture::None);
        look(InRoom(portrait, 1280, 720), 2, Gesture::None);
        look(room, 0, Gesture::None);
        Pyramid p;
        Mask mask;
        const Frame someone = InRoom(portrait, 1280, 720);
        p.Build(someone);
        const auto face = faces.Find(p, 640);
        CHECK(face.has_value());
        if (face) {
            CHECK(face->eye[0].x < face->nose.x && face->nose.x < face->eye[1].x && face->mouth.y > face->nose.y && face->nose.y > face->eye[0].y);
            CHECK(std::abs(face->nose.x - 640) < 100 && face->box.w > 60 && face->box.w < 260);
        }
        people.Find(p, mask);
        std::printf("  the woman is %.0f%% person\n", mask.Share() * 100);
        CHECK(mask.Share() > 0.05f && mask.Share() < 0.4f);
        p.Build(room);
        CHECK(!faces.Find(p, 640));
        people.Find(p, mask);
        CHECK(mask.Share() < 0.01f);
    }

    std::printf("What happens to the picture\n");
    double t = 1000;
    const Frame someone = InRoom(portrait, 1280, 720);
    {
        Motion motion(models, 1, true);
        Settings s;
        const auto run = [&](const Frame& in, int pictures_) { Frame f; for (int i = 0; i < pictures_; ++i, t += 1 / 30.0) { f = in; motion.Process(f, t); } return f; };
        s.blur = false; motion.Use(s);
        CHECK(run(someone, 3).nv12 == someone.nv12);  // nothing on, nothing changed
        s.blur = true; motion.Use(s);
        Frame f = run(someone, 5);
        CHECK(Rough(f, 40, 40, 200) < 0.1 * Rough(someone, 40, 40, 200));      // the room is blurred
        CHECK(Rough(f, 1040, 480, 200) < 0.1 * Rough(someone, 1040, 480, 200));
        CHECK(Rough(f, 600, 340, 80) > 0.8 * Rough(someone, 600, 340, 80));    // the face is not
        const Frame nobody = InRoom({}, 1280, 720);
        CHECK(Rough(run(nobody, 5), 600, 340, 80) < 0.1 * Rough(nobody, 600, 340, 80));

        for (bool blur : {true, false}) {
            s.blur = blur; motion.Use(s);
            run(someone, 5);
            motion.ToggleVanish(true);
            f = someone; motion.Process(f, t += 1 / 30.0);
            CHECK(Black(f) && motion.Now().vanished);  // at once, and completely
            CHECK(Black(run(someone, 30)));
            motion.Celebrate(Gesture::Confetti);
            motion.ToggleFreeze();
            CHECK(Black(run(someone, 10)));            // nothing shows through
            motion.ToggleVanish(true);
            f = someone; motion.Process(f, t += 1 / 30.0);
            CHECK(!Black(f) && !motion.Now().vanished && !motion.Now().frozen);
        }
        CHECK(run(someone, 3).nv12 == someone.nv12);  // blur is off, and no trace is left

        s.gestures = true; motion.Use(s);
        run(someone, 60);
        motion.ToggleFreeze();
        run(someone, 15);
        const Frame dark = InRoom({}, 1280, 720);
        f = run(dark, 5);
        CHECK(motion.Now().frozen);
        CHECK(f.nv12 == someone.nv12);
        { size_t n = 0; for (size_t i = 0; i < f.nv12.size(); ++i) n += f.nv12[i] != someone.nv12[i]; if (n) std::printf("%zu differ\n", n); }
        motion.Reset();
        CHECK(run(dark, 20).nv12 == dark.nv12 && !motion.Now().frozen);

        Read zoom;
        zoom.zooming = true; zoom.stretch = 2; zoom.zoom_from = zoom.zoom_at = {0.5f, 0.5f};
        s.gestures = false; motion.Use(s);
        for (int i = 0; i < 40; ++i) { motion.Pretend(zoom); run(someone, 1); }
        CHECK(std::abs(motion.Now().zoom - 2) < 0.05f);
        f = run(someone, 1);
        CHECK(std::abs(int(f.nv12[360 * 1280 + 640]) - someone.nv12[360 * 1280 + 640]) < 25);
        motion.Reset();
        CHECK(run(someone, 90).nv12 == someone.nv12);
    }
    for (bool blur : {false, true}) {  // from the menu, with gestures off and nothing done before
        Motion motion(models, 1, true);
        Settings s;
        s.blur = blur; motion.Use(s);
        const Frame dark = InRoom({}, 1280, 720);
        const auto run = [&](const Frame& in, int n) { Frame f; for (int i = 0; i < n; ++i, t += 1 / 30.0) { f = in; motion.Process(f, t); } return f; };
        const Frame before = run(someone, 10);
        motion.ToggleFreeze();
        run(someone, 15);
        const Frame held = run(dark, 60);
        CHECK(motion.Now().frozen);
        CHECK(std::abs(Rough(held, 600, 340, 80) - Rough(before, 600, 340, 80)) < 0.5 && std::abs(int(held.nv12[500 * 1280 + 640]) - before.nv12[500 * 1280 + 640]) < 6);
        motion.ToggleFreeze();
        run(dark, 15);
        CHECK(!motion.Now().frozen);
    }
    std::printf("The zap\n");
    for (bool blur : {true, false}) for (bool card : {false, true}) {
        Motion motion(models, 1, true);
        Settings s;
        s.blur = blur; s.after = card ? After::Mole : After::Black; motion.Use(s);
        const auto run = [&](const Frame& in, int n) { Frame f; for (int i = 0; i < n; ++i, t += 1 / 30.0) { f = in; motion.Process(f, t); } return f; };
        const Frame before = run(someone, 10);
        motion.ToggleVanish();
        run(someone, 1);
        const Frame half = run(someone, 14);
        CHECK(!motion.Now().vanished && half.nv12 != before.nv12 && !Black(half));  // still going, and looking like it
        motion.Celebrate(Gesture::Confetti);
        motion.ToggleFreeze();                                                      // neither may interrupt it
        const Frame gone = run(someone, 40);
        CHECK(motion.Now().vanished && !motion.Now().frozen && Black(gone) == !card);
        const Frame dark = InRoom({}, 1280, 720);
        CHECK(run(dark, 1).nv12 == gone.nv12);                                      // whatever the webcam sees, none of it shows
        if (card) { CHECK(Rough(gone, 0, 600, 100) > 0.5); CHECK(!Black(run(InRoom({}, 640, 480), 1))); run(someone, 1); }
        motion.ToggleVanish();
        CHECK(run(someone, 6).nv12 != before.nv12 && !motion.Now().vanished);       // on the way back
        run(someone, 40);
        if (!blur) CHECK(run(someone, 1).nv12 == someone.nv12);                     // and no trace is left
        motion.ToggleVanish(); run(someone, 5);
        motion.ToggleVanish(); run(someone, 1);
        CHECK(motion.Now().vanished);                                               // asked twice: at once
        motion.ToggleVanish(true); run(someone, 1);
        CHECK(!motion.Now().vanished);
        motion.ToggleVanish(); run(someone, 5);
        motion.Leave();
        CHECK(motion.Now().vanished);                                               // the call ended half way: gone, not back
        motion.Reset(); run(someone, 1);
        CHECK(!motion.Now().vanished);
        motion.ToggleFreeze(); run(someone, 20);
        CHECK(motion.Now().frozen);
        motion.ToggleVanish(); run(dark, 1);
        CHECK(motion.Now().vanished);                                               // a frozen picture never comes alive on its way out
    }
    std::printf("Every way of going, to everything that others can see\n");
    {
        PersonFinder people(models);
        const auto person = [&](const Frame& f) { Pyramid p; Mask k; p.Build(f); people.Find(p, k); return k.Share(); };
        Frame own;
        own.width = 640; own.height = 480;
        own.nv12.assign(Nv12Size(640, 480), 90);
        const Frame elsewhere = InRoom({}, 1280, 720);
        for (Exit exit : {Exit::Zap, Exit::Fizzle, Exit::Burrow, Exit::Plughole, Exit::Timber})
            for (After after : {After::Black, After::Mole, After::Room, After::Picture})
                {
                    const bool blur = (int(exit) + int(after)) % 2;  // each way and each ending both with and without. All of both takes too long when checking memory
                    Motion motion(models, 1, true);
                    Settings s;
                    s.exit = exit; s.after = after; s.blur = blur; motion.Use(s);
                    motion.UsePicture(own);
                    const auto run = [&](const Frame& in, int n) { Frame f; for (int i = 0; i < n; ++i, t += 1 / 30.0) { f = in; motion.Process(f, t); } return f; };
                    const Frame before = run(someone, after == After::Room ? 100 : 5);
                    motion.ToggleVanish();
                    CHECK(run(someone, 16).nv12 != before.nv12 && !motion.Now().vanished && motion.Now().exit == exit);
                    const Frame gone = run(someone, 50);
                    CHECK(motion.Now().vanished && motion.Now().empty == (after == After::Room) && motion.Now().sees == after);
                    CHECK(Black(gone) == (after == After::Black) && (after == After::Mole || person(gone) < 0.01f));  // the mole passes for a person
                    if (after != After::Room) CHECK(run(elsewhere, 1).nv12 == gone.nv12);      // nothing of the webcam shows
                    if (after == After::Picture) CHECK(gone.nv12[360 * 1280 + 640] == 90);
                    motion.ToggleVanish();
                    CHECK(run(someone, 12).nv12 != before.nv12 && !motion.Now().vanished);
                    run(someone, 50);
                    if (!blur) CHECK(run(someone, 1).nv12 == someone.nv12);                    // and no trace is left
                    motion.ToggleVanish(); run(someone, 12);
                    motion.ToggleVanish(true);
                    CHECK(Black(run(someone, 1)) && motion.Now().vanished && motion.Now().sees == After::Black);  // the shortcut, half way: black, whatever was chosen
                    motion.ToggleVanish();
                    if (after != After::Room) {                                                // and back from black, not from the picture
                        const Frame dark = run(someone, 1);
                        CHECK(std::accumulate(dark.nv12.begin(), dark.nv12.begin() + 1280 * 720, 0.0) / (1280 * 720) < 18);  // but for the zap's beam
                    }
                    motion.Reset(); run(someone, 2);
                    motion.ToggleVanish(); run(someone, 12);
                    motion.Leave();
                    CHECK(motion.Now().vanished && (after == After::Mole ? run(someone, 1).nv12 == run(elsewhere, 1).nv12 : person(run(someone, 1)) < 0.01f));           // the call ends half way
                }
        {   // nobody to be found, a picture that is not there, and an odd size
            for (Exit exit : {Exit::Burrow, Exit::Plughole, Exit::Timber}) for (const Frame* f : {&elsewhere, &hands, &thumb}) {
                Motion motion(models, 1, true);
                Settings s;
                s.exit = exit; s.after = After::Picture; s.blur = false; motion.Use(s);
                for (int i = 0; i < 70; ++i, t += 1 / 30.0) { Frame g = *f; if (i == 5) motion.ToggleVanish(); motion.Process(g, t); if (i == 69) CHECK(Black(g)); }
            }
        }
        Motion motion(models, 1, true);
        Settings s;
        s.exit = Exit::Surprise; motion.Use(s);
        const auto run = [&](int n) { for (int i = 0; i < n; ++i, t += 1 / 30.0) { Frame f = someone; motion.Process(f, t); } };
        Exit last = Exit::None;
        std::vector<bool> had(7);
        for (int i = 0; i < 24; ++i) {
            run(1); motion.ToggleVanish(); run(3);
            const Exit now = motion.Now().exit;
            CHECK(now != last && now != Exit::None && now != Exit::Surprise);                  // never the same twice running
            had[size_t(now)] = true;
            motion.ToggleVanish(); run(1);
            motion.ToggleVanish(); run(3);
            CHECK(motion.Now().exit == now);                                                  // and back the way they went
            motion.Reset();
            last = now;
        }
        CHECK(std::count(had.begin(), had.end(), true) == 5);
    }
    std::printf("A gesture cannot undo the shortcut\n");
    for (bool room : {false, true}) {
        Motion motion(models, 1, true);
        Settings s;
        s.exit = Exit::None; s.after = room ? After::Room : After::Black; motion.Use(s);
        const auto run = [&](int n) { for (int i = 0; i < n; ++i, t += 1 / 30.0) { Frame f = someone; motion.Process(f, t); } return motion.Now().vanished; };
        Read temple;
        temple.fired = Gesture::Vanish;
        run(room ? 90 : 5);
        motion.Pretend(temple);     CHECK(run(2));                          // gone with a gesture,
        CHECK(motion.Now().empty == room);
        motion.Pretend(temple);     CHECK(!run(2));                         // and back with one
        motion.ToggleVanish(true);  CHECK(run(2));
        motion.Pretend(temple);     CHECK(run(2) && !motion.Now().empty);   // gone with the shortcut: a gesture does nothing
        motion.Leave();
        motion.Pretend(temple);     CHECK(run(2));                          // nor in the next call
        motion.ToggleVanish();      CHECK(!run(2));                         // the tray menu does
        if (room) {
            run(90);
            motion.Pretend(temple); CHECK(run(2) && motion.Now().empty);
            motion.ToggleVanish(true); CHECK(run(2) && !motion.Now().empty);
            motion.Pretend(temple); CHECK(run(2) && !motion.Now().empty);   // from an empty room to black, and it stays black
            motion.Reset();         CHECK(!run(2));
        }
        run(5);
        motion.Pretend(temple);     CHECK(run(2));
        motion.Pretend(temple);     CHECK(!run(2));                         // and then gestures work as before
    }
    std::printf("Leaving an empty room\n");
    {
        const Frame empty = InRoom({}, 1280, 720), other = InRoom(thumb, 1280, 720);
        const auto change = [](Frame f, int by) { for (size_t i = 0; i < size_t{f.width} * f.height; ++i) f.nv12[i] = uint8_t(std::clamp(f.nv12[i] + by, 16, 235)); return f; };
        const auto slide = [](const Frame& f, uint32_t by) { Frame g = f; for (uint32_t y = 0; y < f.height * 3 / 2; ++y) for (uint32_t x = 0; x + by < f.width; ++x) g.nv12[size_t{y} * f.width + x] = f.nv12[size_t{y} * f.width + x + by]; return g; };
        const auto lean = [&](uint32_t by) {  // the person moves across, and the room does not
            Frame f = empty;
            const uint32_t x0 = (f.width - portrait.width) / 2 & ~1u;
            for (uint32_t y = 0; y < f.height * 3 / 2; ++y)
                if (y >= f.height - portrait.height && (y < f.height || y >= f.height + (f.height - portrait.height) / 2))
                    std::copy_n(&someone.nv12[size_t{y} * f.width + x0], portrait.width, &f.nv12[size_t{y} * f.width + x0 + by]);
            return f;
        };
        PersonFinder people(models);
        const auto person = [&](const Frame& f) { Pyramid p; Mask m; p.Build(f); people.Find(p, m); return m.Share(); };
        const auto mean = [](const Frame& f, uint32_t x0, uint32_t y0, uint32_t n) { double s = 0; for (uint32_t y = y0; y < y0 + n; ++y) for (uint32_t x = x0; x < x0 + n; ++x) s += f.nv12[size_t{y} * f.width + x]; return s / n / n; };
        CHECK(person(someone) > 0.05f);
        for (bool blur : {false, true}) {
            Motion motion(models, 1, true);
            Settings s;
            s.blur = blur; s.after = After::Room; s.exit = Exit::Fizzle; motion.Use(s);
            const auto run = [&](const Frame& in, int n) { Frame f; for (int i = 0; i < n; ++i, t += 1 / 30.0) { f = in; motion.Process(f, t); } return f; };
            run(someone, 10);
            motion.ToggleVanish(); run(someone, 40);
            CHECK(motion.Now().vanished && !motion.Now().empty && Black(run(someone, 1)));   // too soon: nothing learned, so black
            motion.ToggleVanish(); run(someone, 40);
            run(someone, 90);
            CHECK(motion.Now().note.starts_with("Room learned"));
            motion.ToggleVanish();
            const Frame half = run(someone, 15);
            CHECK(!motion.Now().vanished && person(half) > 0.05f);
            const Frame gone = run(someone, 30);
            CHECK(motion.Now().vanished && motion.Now().empty && !Black(gone) && person(gone) < 0.01f);
            if (!blur) CHECK(std::abs(Rough(gone, 40, 100, 100) - Rough(empty, 40, 100, 100)) < 1);  // the rest of the room is live
            else CHECK(Rough(gone, 40, 100, 100) < 3);
            for (int i = 0; i < 24; ++i) { const Frame f = run(lean(8 * std::min(i, 24 - i)), 1); CHECK(motion.Now().empty && person(f) < 0.01f); }
            const Frame dim = run(change(someone, -35), 12);                                  // somebody turns a lamp off
            CHECK(motion.Now().empty && person(dim) < 0.01f);
            CHECK(std::abs((mean(dim, 600, 500, 80) - mean(gone, 600, 500, 80)) + 35) < 12);  // and it does so behind them too
            run(someone, 12);
            CHECK(motion.Now().empty);
            motion.ToggleVanish();
            run(someone, 40);
            CHECK(!motion.Now().vanished && !motion.Now().empty && person(run(someone, 1)) > 0.05f);
            motion.ToggleVanish(true); run(someone, 1);
            CHECK(motion.Now().vanished && !motion.Now().empty && Black(run(someone, 1)));   // the shortcut is always black
            motion.ToggleVanish(true); run(someone, 30);
            motion.ToggleVanish(); run(someone, 40);
            CHECK(motion.Now().empty);
            motion.ToggleVanish(true);
            CHECK(Black(run(someone, 1)) && motion.Now().vanished);                          // from an empty room too
            motion.ToggleVanish(true); run(someone, 30);
            motion.ToggleVanish(); run(someone, 40);
            CHECK(motion.Now().empty);
            CHECK(Black(run(slide(someone, 100), 2)) && motion.Now().vanished);              // the laptop is moved: black, not a glimpse
            motion.ToggleVanish(); run(someone, 90);
            motion.ToggleVanish(); run(someone, 40);
            CHECK(motion.Now().empty);
            motion.Leave();
            CHECK(motion.Now().vanished && Black(run(someone, 1)));                          // the next call opens in black
            motion.ToggleVanish(); run(someone, 35);
            motion.ToggleVanish(); run(someone, 40);
            CHECK(Black(run(someone, 1)));                                                   // and the room was forgotten
            motion.Reset(); run(someone, 90);
            motion.ToggleVanish(); run(someone, 40);
            CHECK(motion.Now().empty && Black(run(InRoom({}, 640, 480), 1)));                // another webcam
        }
        for (const Frame* f : {&other, &hands}) {  // other people, and an odd size of picture
            Motion motion(models, 1, true);
            Settings s;
            s.blur = false; s.after = After::Room; s.exit = Exit::Fizzle; motion.Use(s);
            for (int i = 0; i < 130; ++i, t += 1 / 30.0) { Frame g = *f; if (i == 80) motion.ToggleVanish(); motion.Process(g, t); }
            CHECK(motion.Now().vanished);
        }
        {   // the painting is left unfinished when the app closes, and does not hold it up
            Motion motion(models, 1);
            Settings s;
            s.after = After::Room; motion.Use(s);
            for (int i = 0; i < 60; ++i, t += 1 / 30.0) { Frame g = someone; motion.Process(g, t); }
        }
    }
    std::printf("Freeze never shows an earlier call, and never lets go by itself\n");
    for (bool blur : {false, true}) for (bool gestures : {false, true}) {
        const auto plain = [](uint32_t w, uint32_t h, uint8_t luma) {
            Frame f; f.width = w; f.height = h; f.nv12.assign(Nv12Size(w, h), 128);
            std::fill_n(f.nv12.begin(), size_t{w} * h, luma);
            return f;
        };
        const Frame first = plain(1280, 720, 60), second = plain(1280, 720, 200), other = plain(640, 480, 200);
        Motion motion(models, 1, true);
        Settings s;
        s.blur = blur; s.gestures = gestures; motion.Use(s);
        const auto run = [&](const Frame& in, int n) { Frame f; for (int i = 0; i < n; ++i, t += 1 / 30.0) { f = in; motion.Process(f, t); } return f; };
        const auto near_ = [](const Frame& f, int luma) { return std::abs(int(f.nv12[f.nv12.size() / 3]) - luma) <= 2; };
        for (int early : {1, 3, 12, 30}) {
            CHECK(near_(run(first, 60), 60));
            motion.Leave();
            t += 8 * 3600;
            run(second, early);
            motion.ToggleFreeze();
            CHECK(near_(run(second, 20), 200) && motion.Now().frozen);
            motion.Reset();
        }
        run(first, 60);
        motion.ToggleFreeze();
        run(first, 2);  // still fading in
        for (int i = 0; i < 10; ++i) CHECK(near_(run(other, 1), 60) && motion.Now().frozen);  // another webcam takes over
        CHECK(near_(run(second, 5), 60) && motion.Now().frozen);
        motion.Leave();
        CHECK(motion.Now().vanished && !motion.Now().frozen);
        CHECK(Black(run(second, 5)));  // frozen when the call ended, so the next one opens in black
        motion.ToggleVanish(true);
        CHECK(near_(run(second, 5), 200) && !motion.Now().vanished);
        motion.Leave();
        CHECK(near_(run(second, 1), 200));  // nothing hidden, nothing changed
    }
    std::printf("Gestures through the whole chain\n");
    for (auto [picture, party] : {std::pair{&thumb, true}, {&fist, false}, {&hands, false}}) {
        Motion motion(models, 1, true);
        Settings s;
        s.blur = false; s.gestures = true; motion.Use(s);
        const Frame in = InRoom(*picture, 1280, 720);
        size_t changed = 0;
        for (int i = 0; i < 60; ++i, t += 1 / 30.0) { Frame f = in; motion.Process(f, t); changed += f.nv12 != in.nv12; }
        CHECK((changed > 5) == party);
        CHECK(!motion.Now().vanished);
        s.allowed.confetti = false; motion.Use(s);
    }
    std::printf("Clapping, made from a photograph of a hand\n");
    for (bool meet : {true, false}) {
        Motion motion(models, 1, true);
        Settings s;
        s.blur = false; s.gestures = true; motion.Use(s);
        size_t changed = 0;
        const double began = t;
        for (int i = 0; i < 60; ++i, t += 1 / 30.0) {
            const auto gap = [&](double at) { return (meet ? 60 : 300) + 100 * float(1 + std::cos((at - began) / 0.33 * 6.2832)); };
            Frame f = Clap(hands, gap(t), 0.4f * std::abs(gap(t + 1 / 60.0) - gap(t - 1 / 60.0)), 1);
            const auto before = f.nv12;
            motion.Process(f, t);
            changed += f.nv12 != before;
        }
        CHECK((changed > 20) == meet && (meet || !changed));
        CHECK(motion.Now().parties == int(meet) && !motion.Now().vanished);  // one round of applause, however many claps
    }
    std::printf("Every size, changing as it goes\n");
    {
        Motion motion(models, 1, true);
        Settings s;
        s.gestures = true; motion.Use(s);
        for (auto [w, h] : {std::pair{1920u, 1080u}, {640u, 480u}, {640u, 360u}, {16u, 16u}, {424u, 240u}, {1024u, 768u}, {3840u, 2160u}, {1280u, 720u}}) {
            Frame in = InRoom(portrait, w, h);
            for (int i = 0; i < 12; ++i, t += 1 / 30.0) {
                Frame f = in;
                if (i == 3) { motion.Celebrate(Gesture::Hearts); motion.Celebrate(Gesture::Applause); }
                if (i == 5) motion.ToggleFreeze();
                if (i == 8 || i == 10) motion.ToggleVanish();
                motion.Process(f, t);
                CHECK(f.width == w && f.height == h && f.nv12.size() == in.nv12.size());
            }
        }
    }
    std::printf("With its own threads, at full size\n");
    {
        const unsigned cores = std::thread::hardware_concurrency();
        Motion motion(models, cores > 4 ? 3 : 1);
        Settings s;
        s.gestures = true; motion.Use(s);
        const Frame in = InRoom(thumb, 1920, 1080);
        const auto start = std::chrono::steady_clock::now();
        bool party = false;
        for (int i = 0; i < 90; ++i) {
            Frame f = in;
            motion.Process(f, std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
            party |= Rough(f, 700, 100, 500) > 0.2;
            std::this_thread::sleep_until(start + std::chrono::milliseconds(33 * (i + 1)));
        }
        const Report r = motion.Now();
        std::printf("  on %u cores: %.1f ms a picture, %.1f ms to find hands\n", cores, r.picture_ms, r.track_ms);
        CHECK(party);
#ifndef MOLECAM_CHECK_MEMORY  // which makes everything slower
        CHECK(r.picture_ms < 60);
#endif
    }
    std::printf(failures ? "%d checks failed\n" : "All motion tests passed\n", failures);
    return failures != 0;
}
