# How `models/` was made

Only needed to change a model. The results are in the repo.

1. Download from `https://storage.googleapis.com/mediapipe-models/`: `hand_landmarker/hand_landmarker/float16/1/hand_landmarker.task`
   (a zip holding `hand_detector.tflite` and `hand_landmarks_detector.tflite`),
   `face_detector/blaze_face_short_range/float16/1/blaze_face_short_range.tflite` as `face.tflite`, and
   `image_segmenter/selfie_segmenter/float16/1/selfie_segmenter.tflite` as `selfie.tflite`.
2. Convert each: `python -m tf2onnx.convert --opset 17 --tflite NAME.tflite --output NAME.onnx`
3. `python repair.py selfie.onnx` replaces the one operation that the converter does not know.
4. `python pack.py ../../models` stores the weights as 16-bit, as Google ships them, under the names that the app expects.

The converted models were compared with the originals on the same picture: the largest difference was 0.0004.
