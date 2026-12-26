// Fast work on whole pictures, shared out between a few threads.
#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace molecam {

class Crew {
public:
    explicit Crew(unsigned helpers);
    ~Crew();
    // Calls work(first, last) for bands of 0..rows until all are done.
    void Rows(uint32_t rows, const std::function<void(uint32_t, uint32_t)>& work);

private:
    void Help();
    std::vector<std::thread> helpers_;
    std::mutex lock_;
    std::condition_variable start_, done_;
    const std::function<void(uint32_t, uint32_t)>* work_ = nullptr;
    uint32_t rows_ = 0, bands_ = 0;
    uint32_t next_ = 0, left_ = 0;
    uint64_t job_ = 0;
    bool closing_ = false;
};

// One channel of numbers.
struct Plane {
    uint32_t w = 0, h = 0;
    std::vector<float> at;
    void Size(uint32_t nw, uint32_t nh) { w = nw; h = nh; at.resize(size_t{nw} * nh); }
    float& operator()(uint32_t x, uint32_t y) { return at[size_t{y} * w + x]; }
    float operator()(uint32_t x, uint32_t y) const { return at[size_t{y} * w + x]; }
    float Sample(float x, float y) const;  // between points, holding the edges
};

void BoxBlur(Plane& p, int radius, int passes, std::vector<float>& scratch);
void Resize(const Plane& from, Plane& to);  // to its own size
void Grow(Plane& p, int radius);            // each point takes the largest value within the radius

// Reads a small 8-bit picture as if it were larger, one row at a time.
class Enlarger {
public:
    void Set(uint32_t from_w, uint32_t from_h, uint32_t to_w, uint32_t to_h);
    // Writes to_w values, multiplied by 128, for row y. `channels` interleaved values per point.
    void Row(const uint8_t* from, uint32_t y, int channels, uint16_t* out, std::vector<uint16_t>& scratch) const;

private:
    uint32_t fw_ = 0, fh_ = 0, tw_ = 0, th_ = 0;
    std::vector<uint32_t> x_;
    std::vector<uint16_t> f_;
};

}  // namespace molecam
