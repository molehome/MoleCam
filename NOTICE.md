# Acknowledgements and licences

MoleCam. Copyright 2026 molehome. Its own code is under the [Apache License 2.0](LICENSE), and was written for this
project. No code was taken from the projects below.

| | Licence | Used for |
|---|---|---|
| [MediaPipe models](https://ai.google.dev/edge/mediapipe/solutions/guide) by Google: hand landmarker, BlazeFace short range, selfie segmenter | Apache 2.0 | `models/`, converted to ONNX with [tf2onnx](https://github.com/onnx/tensorflow-onnx). The weights are unchanged |
| [LaMa](https://github.com/advimman/lama) (big-lama) by Roman Suvorov and others, Samsung Research | Apache 2.0 | `models/room.onnx`: paints the room behind you. Converted and made smaller by `tools/room/convert.py`, from the copy published by [Sanster](https://github.com/Sanster/models/releases/tag/add_big_lama) |
| [MediaPipe test photographs](https://github.com/google-ai-edge/mediapipe) by Google | Apache 2.0 | `tests/pictures/` |
| [ONNX Runtime](https://github.com/microsoft/onnxruntime) 1.32.0 by Microsoft | MIT | Runs the models. Shipped as `onnxruntime.dll` |
| Visual C++ runtime by Microsoft | Visual Studio redistributable terms | Shipped as `msvcp140.dll`, `msvcp140_1.dll`, `vcruntime140.dll` and, for Intel and AMD, `vcruntime140_1.dll` |
| [Inno Setup](https://jrsoftware.org/isinfo.php) by Jordan Russell and Martijn Laan | Inno Setup License | Makes the setup program, and is part of it |
| [Fluent Emoji](https://github.com/microsoft/fluentui-emoji) by Microsoft | MIT, in `site/art/LICENSE-fluent-emoji.txt` | Four hands on the website (Vanish, Zoom, Confetti and Hearts), all altered. Not part of the app. The hands that clap, on the website and in the app, are our own drawings |
| [Windows-Camera samples](https://github.com/microsoft/Windows-Camera) by Microsoft, [VCamSample](https://github.com/smourier/VCamSample) by Simon Mourier | MIT | Showed how Windows 11 expects a virtual camera to behave |
| [Slipring](https://github.com/AhsanAyaz/slipring) by Ahsan Ayaz | GPL 3.0 or later | The idea of vanishing from a call with a gesture. None of its code is here |

The Microsoft Store badges in `site/public/img/` are Microsoft's artwork and trademarks, unaltered, from its [badge page](https://apps.microsoft.com/badge). They are not under this
project's licence, and are not part of the app: use them only as Microsoft's guidelines there allow.

The full licences ship in the `licences` folder.
