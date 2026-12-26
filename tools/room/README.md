# The model that paints the room
`models/room.onnx` is [LaMa](https://github.com/advimman/lama) (Apache 2.0). Nothing here is needed to build MoleCam.

    pip install torch==2.8.0 onnx
    curl -LO https://github.com/Sanster/models/releases/download/add_big_lama/big-lama.pt
    python convert.py big-lama.pt room.onnx

- SHA-256 of `big-lama.pt`: `344c77bbcb158f17dd143070d1e789f38a66c04202311ae3a258ef66667a9ea9`
- It goes from 206 MB to 58 MB. On two test pictures the result differed from the original by less than 1 step in 255 on average.
- One painting takes about 2 seconds on one processor core, whatever the size of the video.
