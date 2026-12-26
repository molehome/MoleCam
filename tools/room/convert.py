"""Turns LaMa (https://github.com/advimman/lama, Apache 2.0) into the model that MoleCam ships: python convert.py big-lama.pt room.onnx

The network is LaMa's, with its weights. Three things differ, none of which shows:
- the Fourier transforms are written out as matrix products, which every runtime has;
- the size is fixed at 512 x 288;
- the weights are stored in 8 bits, or 16 in the first and last few layers, which are fussy, with a scale for each channel.
  They are turned back to 32 when the model is loaded.
Needs torch 2.8 and onnx.
"""
import math, sys
import numpy as np, onnx, torch, torch.nn.functional as F
from onnx import helper, numpy_helper
W, H = 512, 288


def waves(n):
    a = 2 * math.pi * torch.outer(torch.arange(n), torch.arange(n)).double() / n
    return (a.cos() / math.sqrt(n)).float(), (a.sin() / math.sqrt(n)).float()


class Lama(torch.nn.Module):
    def __init__(self, state):
        super().__init__()
        self.s = {k.removeprefix('generator.model.'): v for k, v in state.items()}
        w, h = W // 8, H // 8
        self.half = w // 2 + 1
        c, s = waves(w)
        self.cw, self.sw = c[:, :self.half], s[:, :self.half]
        twice = torch.full((self.half, 1), 2.0); twice[0] = twice[-1] = 1
        self.cb, self.sb = c[:self.half] * twice, s[:self.half] * twice
        self.ch, self.sh = waves(h)

    def norm(self, x, k): return F.batch_norm(x, self.s[k + 'running_mean'], self.s[k + 'running_var'], self.s[k + 'weight'], self.s[k + 'bias'])

    def conv(self, x, k, pad=1, stride=1): return F.conv2d(F.pad(x, (pad,) * 4, 'reflect') if pad else x, self.s[k + 'weight'], self.s.get(k + 'bias'), stride)

    def fourier(self, x, k):
        r, i = x @ self.cw, -(x @ self.sw)
        r, i = self.ch @ r + self.sh @ i, self.ch @ i - self.sh @ r
        n, h = x.shape[1], H // 8
        y = torch.stack([r, i], 2).reshape(1, 2 * n, h, self.half)
        y = F.relu(self.norm(self.conv(y, k + 'conv_layer.', 0), k + 'bn.')).reshape(1, n, 2, h, self.half)
        r, i = y[:, :, 0], y[:, :, 1]
        r, i = self.ch @ r - self.sh @ i, self.ch @ i + self.sh @ r
        return r @ self.cb - i @ self.sb

    def step(self, l, g, k):
        f = k + 'ffc.'
        a = self.conv(l, f + 'convl2l.') + self.conv(g, f + 'convg2l.')
        q = F.relu(self.norm(self.conv(g, f + 'convg2g.conv1.0.', 0), f + 'convg2g.conv1.1.'))
        b = self.conv(l, f + 'convl2g.') + self.conv(q + self.fourier(q, f + 'convg2g.fu.'), f + 'convg2g.conv2.', 0)
        return F.relu(self.norm(a, k + 'bn_l.')), F.relu(self.norm(b, k + 'bn_g.'))

    def forward(self, picture, hole):  # 0 to 1, with 1 where the hole is
        x = torch.cat([picture * (1 - hole), hole], 1)
        x = F.relu(self.norm(self.conv(x, '1.ffc.convl2l.', 3), '1.bn_l.'))
        for i in (2, 3): x = F.relu(self.norm(self.conv(x, f'{i}.ffc.convl2l.', 1, 2), f'{i}.bn_l.'))
        l = F.relu(self.norm(self.conv(x, '4.ffc.convl2l.', 1, 2), '4.bn_l.'))
        g = F.relu(self.norm(self.conv(x, '4.ffc.convl2g.', 1, 2), '4.bn_g.'))
        for i in range(5, 23):
            a, b = self.step(l, g, f'{i}.conv1.')
            a, b = self.step(a, b, f'{i}.conv2.')
            l, g = l + a, g + b
        x = torch.cat([l, g], 1)
        for i in (24, 27, 30):
            x = F.conv_transpose2d(x, self.s[f'{i}.weight'], self.s[f'{i}.bias'], 2, 1, 1)
            x = F.relu(self.norm(x, f'{i + 1}.'))
        return torch.sigmoid(self.conv(x, '34.', 3))


def shrink(model):
    g, nodes, kept = model.graph, [], []
    turned = {n.input[1] for n in g.node if n.op_type == 'ConvTranspose'}

    fine = {n.input[1] for n in [x for x in g.node if 'Conv' in x.op_type][:5]} | turned | {[x for x in g.node if x.op_type == 'Conv'][-1].input[1]}

    def store(name, a):
        if a.dtype != np.float32 or a.ndim < 4 or a.size < 4096: return kept.append(numpy_helper.from_array(a, name))
        most, kind = (32767, np.int16) if name in fine else (127, np.int8)
        scale = np.maximum(np.abs(a).max(tuple(i for i in range(4) if i != int(name in turned)), keepdims=True), 1e-12) / most
        kept.extend([numpy_helper.from_array(np.round(a / scale).astype(kind), name + '_8'), numpy_helper.from_array(scale.astype(np.float32), name + '_s')])
        nodes.extend([helper.make_node('Cast', [name + '_8'], [name + '_f'], to=onnx.TensorProto.FLOAT), helper.make_node('Mul', [name + '_f', name + '_s'], [name])])

    for t in g.initializer: store(t.name, numpy_helper.to_array(t).copy())
    rest = []
    for n in g.node:
        if n.op_type == 'Constant' and n.attribute[0].name == 'value': store(n.output[0], numpy_helper.to_array(n.attribute[0].t).copy())
        else: rest.append(n)
    new = helper.make_graph(nodes + rest, 'room', list(g.input), list(g.output), kept)
    return helper.make_model(new, opset_imports=list(model.opset_import), ir_version=model.ir_version, producer_name='LaMa, Apache 2.0, converted for MoleCam')


if __name__ == '__main__':
    source = torch.jit.load(sys.argv[1], map_location='cpu').eval()
    net = Lama(source.state_dict()).eval()
    a, m = torch.rand(1, 3, H, W), torch.zeros(1, 1, H, W); m[..., 80:, 150:360] = 1
    with torch.no_grad():
        print('largest difference from the original:', float(((net(a, m) - source(a, m)) * m).abs().max()))
        torch.onnx.export(net, (a, m), sys.argv[2], input_names=['picture', 'hole'], output_names=['filled'], opset_version=17, dynamo=False)
    small = shrink(onnx.load(sys.argv[2]))
    onnx.checker.check_model(small); onnx.save(small, sys.argv[2])
