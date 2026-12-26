# keep weights as float16, as Google ships them; ONNX Runtime widens them when it loads the model
import onnx, numpy as np, sys
from onnx import numpy_helper as nh, helper as h, TensorProto as T
names={"hand_detector":"palm","hand_landmarks_detector":"hand","face":"face","selfie":"person"}
for src,dst in names.items():
    m=onnx.load(src+".onnx"); g=m.graph; casts=[]; keep=[]
    for i in g.initializer:
        a=nh.to_array(i)
        if a.dtype==np.float32 and a.size>64 and abs(a.astype(np.float16).astype(np.float32)-a).max()<=1e-7:
            keep.append(nh.from_array(a.astype(np.float16),i.name+"_h")); casts.append(h.make_node("Cast",[i.name+"_h"],[i.name],to=T.FLOAT))
        else: keep.append(i)
    del g.initializer[:]; g.initializer.extend(keep); n=list(g.node); del g.node[:]; g.node.extend(casts+n)
    m.producer_name="tf2onnx"; onnx.checker.check_model(m); onnx.save(m,sys.argv[1]+"/"+dst+".onnx")
