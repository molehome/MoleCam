# TFL_Convolution2DTransposeBias -> ConvTranspose
import onnx, numpy as np, sys
from onnx import numpy_helper as nh, helper as h
for f in sys.argv[1:]:
    m=onnx.load(f); g=m.graph; init={i.name:i for i in g.initializer}
    k=[i for i,n in enumerate(g.node) if n.op_type=="TFL_Convolution2DTransposeBias"][0]; n=g.node[k]
    w=nh.to_array(init[n.input[1]]).astype(np.float32); b=nh.to_array(init[n.input[2]]).astype(np.float32)
    g.initializer.append(nh.from_array(w.transpose(3,0,1,2),"up_w")); g.initializer.append(nh.from_array(b,"up_b"))
    # the op works on NHWC
    new=[h.make_node("Transpose",[n.input[0]],["up_in"],perm=[0,3,1,2]),
         h.make_node("ConvTranspose",["up_in","up_w","up_b"],["up_out"],strides=[2,2],kernel_shape=list(w.shape[1:3])),
         h.make_node("Transpose",["up_out"],[n.output[0]],perm=[0,2,3,1])]
    nodes=list(g.node); nodes[k:k+1]=new; del g.node[:]; g.node.extend(nodes)
    m=onnx.shape_inference.infer_shapes(m); onnx.checker.check_model(m); onnx.save(m,f)
