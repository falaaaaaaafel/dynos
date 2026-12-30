"""widen.py IN OUT: turns the half-precision Kokoro model into one that calculates in single precision.

Half precision ends at 65504, and some sentences go past that: the sound is then nothing but NaN. The
weights are as good in 16 bits, so the small file is downloaded and only the arithmetic is widened.
The file is twice as large afterwards, but compresses back to about the size of the download.
"""
import sys

import numpy as np
import onnx
from onnx import TensorProto, numpy_helper

HALF, SINGLE = TensorProto.FLOAT16, TensorProto.FLOAT


def widen(tensor):
    if tensor.data_type == HALF:
        tensor.CopyFrom(numpy_helper.from_array(numpy_helper.to_array(tensor).astype(np.float32), tensor.name))


def walk(graph):
    for tensor in graph.initializer:
        widen(tensor)
    for value in [*graph.input, *graph.output, *graph.value_info]:
        if value.type.tensor_type.elem_type == HALF:
            value.type.tensor_type.elem_type = SINGLE
    for node in graph.node:
        for a in node.attribute:
            if a.HasField("t"):
                widen(a.t)
            if a.HasField("g"):
                walk(a.g)
            if node.op_type == "Cast" and a.name == "to" and a.i == HALF:
                a.i = SINGLE


model = onnx.load(sys.argv[1])
walk(model.graph)
onnx.checker.check_model(model)
onnx.save(model, sys.argv[2])
