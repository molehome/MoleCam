// Writes a test photograph as the fake webcam wants it:  make_picture <folder> <name> <out>
#include "picture.h"
int main(int argc, char** argv) {
    if (argc < 4) return 2;
    const molecam::Frame f = InRoom(Picture(argv[1], argv[2]), 1280, 720);
    FILE* o = std::fopen(argv[3], "wb");
    if (!o) return 1;
    std::fwrite(f.nv12.data(), 1, f.nv12.size(), o);
    return std::fclose(o);
}
