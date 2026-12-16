# ImagingCytometryTools GUI Beta 1.0.0 (C++/Qt)

A single desktop interface for the [ImagingCytometryTools](https://github.com/NiklasVesper/ImagingCytometryTools)
pipeline. The analysis runs natively in C++; the former external CellProfiler
segmentation step is integrated into the app (Cellpose models run via ONNX
Runtime), so the whole workflow — compensation → image prep → segmentation →
subcellular/neighborhood/phenotyping/clustering/galleries — is one window.

## Architecture

```
src/core/   ictcore — pure C++17 library, no Qt (unit-tested)
  compensation   spillover-matrix compensation (run_compensation_IMC)
  tiling         channel image export + large-image splitting
  segmentation   ISegmenter + OnnxCellposeSegmenter (ONNX Runtime)
                 + ExternalMaskSegmenter fallback; cytoplasm = cell − nucleus
  subcellular    per-cell nucleus/cytoplasm intensities (ISO algorithm)
  neighborhood   radius-based cell neighborhoods
  phenotyping    marker-gating rules → cell types/states
  clustering     k-means over marker columns
  galleries      RGB crop montage per cell
  pipeline       ordered step registry + cancellable runner
src/gui/    Qt6 Widgets app: step tree, parameter pages, log dock, worker thread
tests/      dependency-free unit tests for ictcore (ctest)
```

## Build

Requirements: CMake ≥ 3.20, a C++17 compiler, Qt6 (Widgets). Optional:
libtiff (TIFF IO), ONNX Runtime (in-app Cellpose segmentation).

```bash
cmake -B build -DCMAKE_PREFIX_PATH=/path/to/Qt6 \
      -DONNXRUNTIME_ROOT=/path/to/onnxruntime   # optional, for Cellpose
cmake --build build -j
./build/src/gui/ict-gui
```

Core tests (no Qt needed):

```bash
cmake -B build -DICT_BUILD_GUI=OFF && cmake --build build -j && ctest --test-dir build
```

## Preparing Cellpose models for the in-app segmentation

Export your trained Cellpose models to ONNX once (Python side, one-time):

```bash
pip install cellpose onnx onnxsim
python -m cellpose --export_onnx --model_path /path/to/model --save_path model.onnx
```

Then select the `.onnx` files in the Segmentation page. If ONNX Runtime is not
available at build time, the app falls back to loading precomputed label masks
(e.g. exported once from CellProfiler) and still derives cytoplasm, outlines
and centroids itself.

## Pipeline steps (same order as the Python `main.py`)

1. Spillover compensation (IMC)
2. Channel image generation
3. Image splitting for segmentation
4. **Segmentation (Cellpose, in-app)** — nuclear + cellular + cytoplasm
5. Subcellular localization (ISO)
6. Neighborhood analysis
7. Phenotyping (cell types and states)
8. Clustering
9. Image galleries
