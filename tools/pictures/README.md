# The pictures of the mole
`mole.cpp` renders the scene from scratch: no photographs or other people's work in it. Nothing here is needed to build MoleCam.

    g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp mole.cpp -o mole
    ./mole 1920 1080 14 mole.ppm          # about 9 minutes on two cores
    ./mole 960 540 10 empty.ppm empty     # the molehill without its mole
    python pack.py mole.ppm empty.ppm ../../pictures

The caption is set in Montserrat (SIL Open Font License).
