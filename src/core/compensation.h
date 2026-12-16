#pragma once
#include "image.h"
#include "matrix.h"
#include <string>

namespace ict {

// Spillover compensation for multiplex imaging (IMC).
// The spillover matrix S has S[i][j] = fraction of fluor j detected in channel i.
// Measured signal m = S * true, so true = S^-1 * m is applied per pixel.
class Compensation {
public:
    // Load a spillover matrix from a text file: first line may be a header of
    // channel names, remaining rows are numeric (tab/space/comma separated).
    static Matrix loadSpilloverMatrix(const std::string& path, std::vector<std::string>* channelNames = nullptr);

    // Apply compensation to every pixel of the stack. The stack channel count
    // must match the matrix size. Returns a new compensated stack (values are
    // clipped at 0, matching the behaviour of the original pipeline).
    static ImageStack apply(const ImageStack& measured, const Matrix& spillover);

    static ImageStack applyInPlace(ImageStack& measured, const Matrix& spillover);
};

} // namespace ict
