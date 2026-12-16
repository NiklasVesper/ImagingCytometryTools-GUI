#include "image.h"

#include <cstring>
#include <fstream>
#include <stdexcept>

#ifdef ICT_WITH_TIFF
#include <tiffio.h>
#endif

namespace ict {

int LabelImage::maxLabel() const {
    int32_t m = 0;
    for (auto v : labels) if (v > m) m = v;
    return m;
}

// ---------------------------------------------------------------------------
// Raw formats (always available, used by tests and as interchange):
//   .f32stack : [uint32 width][uint32 height][uint32 nchannels]
//               [uint32 nameLen][name]... then nchannels * w*h float32
//   .i32raw   : [uint32 width][uint32 height] then w*h int32
// ---------------------------------------------------------------------------

static void putU32(std::ostream& o, uint32_t v) { o.write(reinterpret_cast<const char*>(&v), 4); }
static uint32_t getU32(std::istream& i) { uint32_t v; i.read(reinterpret_cast<char*>(&v), 4); return v; }

ImageStack ImageIO::readStack(const std::string& path) {
#ifdef ICT_WITH_TIFF
    if (path.size() >= 4 && (path.substr(path.size() - 4) == ".tif" || path.substr(path.size()-5) == ".tiff")) {
        TIFF* tif = TIFFOpen(path.c_str(), "r");
        if (!tif) throw std::runtime_error("ImageIO: cannot open " + path);
        ImageStack img;
        int dir = 0;
        do {
            uint32_t w = 0, h = 0;
            TIFFGetField(tif, TIFFTAG_IMAGEWIDTH, &w);
            TIFFGetField(tif, TIFFTAG_IMAGELENGTH, &h);
            if (img.width == 0) { img.width = w; img.height = h; }
            else if ((int)w != img.width || (int)h != img.height)
                throw std::runtime_error("ImageIO: page size mismatch in " + path);
            Channel ch; ch.width = w; ch.height = h; ch.pixels.resize(size_t(w) * h);
            uint16_t bps = 16, spp = 1;
            TIFFGetFieldDefaulted(tif, TIFFTAG_BITSPERSAMPLE, &bps);
            TIFFGetFieldDefaulted(tif, TIFFTAG_SAMPLESPERPIXEL, &spp);
            if (spp != 1) throw std::runtime_error("ImageIO: only single-sample TIFFs supported");
            std::vector<uint16_t> buf(size_t(w) * h);
            for (uint32_t row = 0; row < h; ++row)
                TIFFReadScanline(tif, buf.data() + size_t(row) * w, row);
            const float scale = (bps == 32) ? 1.0f : 1.0f;
            for (size_t i = 0; i < buf.size(); ++i)
                ch.pixels[i] = static_cast<float>(buf[i]) * scale;
            img.channels.push_back(std::move(ch));
            img.channelNames.push_back("channel_" + std::to_string(dir));
            ++dir;
        } while (TIFFReadDirectory(tif));
        TIFFClose(tif);
        return img;
    }
#endif
    if (path.size() >= 9 && path.substr(path.size() - 9) == ".f32stack") {
        std::ifstream in(path, std::ios::binary);
        if (!in) throw std::runtime_error("ImageIO: cannot open " + path);
        ImageStack img;
        img.width = (int)getU32(in);
        img.height = (int)getU32(in);
        const uint32_t n = getU32(in);
        for (uint32_t c = 0; c < n; ++c) {
            const uint32_t len = getU32(in);
            std::string name(len, '\0');
            in.read(name.data(), len);
            img.channelNames.push_back(name);
            Channel ch; ch.width = img.width; ch.height = img.height;
            ch.pixels.resize(size_t(img.width) * img.height);
            in.read(reinterpret_cast<char*>(ch.pixels.data()), ch.pixels.size() * 4);
            img.channels.push_back(std::move(ch));
        }
        return img;
    }
    throw std::runtime_error("ImageIO: unsupported format for " + path);
}

void ImageIO::writeStack(const std::string& path, const ImageStack& img) {
#ifdef ICT_WITH_TIFF
    if (path.size() >= 4 && (path.substr(path.size() - 4) == ".tif" || path.substr(path.size()-5) == ".tiff")) {
        TIFF* tif = TIFFOpen(path.c_str(), "w");
        if (!tif) throw std::runtime_error("ImageIO: cannot create " + path);
        for (size_t c = 0; c < img.channels.size(); ++c) {
            const Channel& ch = img.channels[c];
            TIFFSetField(tif, TIFFTAG_IMAGEWIDTH, (uint32_t)ch.width);
            TIFFSetField(tif, TIFFTAG_IMAGELENGTH, (uint32_t)ch.height);
            TIFFSetField(tif, TIFFTAG_BITSPERSAMPLE, 16);
            TIFFSetField(tif, TIFFTAG_SAMPLESPERPIXEL, 1);
            TIFFSetField(tif, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
            TIFFSetField(tif, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISBLACK);
            TIFFSetField(tif, TIFFTAG_ROWSPERSTRIP, (uint32_t)ch.height);
            std::vector<uint16_t> buf(size_t(ch.width) * ch.height);
            for (size_t i = 0; i < buf.size(); ++i) {
                float v = ch.pixels[i];
                if (v < 0) v = 0;
                if (v > 65535) v = 65535;
                buf[i] = (uint16_t)v;
            }
            for (int row = 0; row < ch.height; ++row)
                TIFFWriteScanline(tif, buf.data() + size_t(row) * ch.width, row);
            TIFFWriteDirectory(tif);
        }
        TIFFClose(tif);
        return;
    }
#endif
    if (path.size() >= 9 && path.substr(path.size() - 9) == ".f32stack") {
        std::ofstream out(path, std::ios::binary);
        if (!out) throw std::runtime_error("ImageIO: cannot create " + path);
        putU32(out, (uint32_t)img.width);
        putU32(out, (uint32_t)img.height);
        putU32(out, (uint32_t)img.channels.size());
        for (size_t c = 0; c < img.channels.size(); ++c) {
            const std::string& name = img.channelNames[c];
            putU32(out, (uint32_t)name.size());
            out.write(name.data(), name.size());
            const Channel& ch = img.channels[c];
            out.write(reinterpret_cast<const char*>(ch.pixels.data()), ch.pixels.size() * 4);
        }
        return;
    }
    throw std::runtime_error("ImageIO: unsupported format for " + path);
}

LabelImage ImageIO::readLabels(const std::string& path) {
#ifdef ICT_WITH_TIFF
    if (path.size() >= 4 && (path.substr(path.size() - 4) == ".tif")) {
        TIFF* tif = TIFFOpen(path.c_str(), "r");
        if (!tif) throw std::runtime_error("ImageIO: cannot open " + path);
        uint32_t w = 0, h = 0;
        TIFFGetField(tif, TIFFTAG_IMAGEWIDTH, &w);
        TIFFGetField(tif, TIFFTAG_IMAGELENGTH, &h);
        LabelImage img; img.width = w; img.height = h;
        img.labels.resize(size_t(w) * h);
        std::vector<uint16_t> buf(size_t(w) * h);
        for (uint32_t row = 0; row < h; ++row)
            TIFFReadScanline(tif, buf.data() + size_t(row) * w, row);
        for (size_t i = 0; i < buf.size(); ++i) img.labels[i] = buf[i];
        TIFFClose(tif);
        return img;
    }
#endif
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("ImageIO: cannot open " + path);
    LabelImage img;
    img.width = (int)getU32(in);
    img.height = (int)getU32(in);
    img.labels.resize(size_t(img.width) * img.height);
    in.read(reinterpret_cast<char*>(img.labels.data()), img.labels.size() * 4);
    return img;
}

void ImageIO::writeLabels(const std::string& path, const LabelImage& labels) {
#ifdef ICT_WITH_TIFF
    if (path.size() >= 4 && (path.substr(path.size() - 4) == ".tif")) {
        TIFF* tif = TIFFOpen(path.c_str(), "w");
        if (!tif) throw std::runtime_error("ImageIO: cannot create " + path);
        TIFFSetField(tif, TIFFTAG_IMAGEWIDTH, (uint32_t)labels.width);
        TIFFSetField(tif, TIFFTAG_IMAGELENGTH, (uint32_t)labels.height);
        TIFFSetField(tif, TIFFTAG_BITSPERSAMPLE, 16);
        TIFFSetField(tif, TIFFTAG_SAMPLESPERPIXEL, 1);
        TIFFSetField(tif, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
        TIFFSetField(tif, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISBLACK);
        TIFFSetField(tif, TIFFTAG_ROWSPERSTRIP, (uint32_t)labels.height);
        std::vector<uint16_t> buf(size_t(labels.width) * labels.height);
        for (size_t i = 0; i < buf.size(); ++i) {
            int32_t v = labels.labels[i];
            buf[i] = (uint16_t)(v < 0 ? 0 : (v > 65535 ? 65535 : v));
        }
        for (int row = 0; row < labels.height; ++row)
            TIFFWriteScanline(tif, buf.data() + size_t(row) * labels.width, row);
        TIFFClose(tif);
        return;
    }
#endif
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("ImageIO: cannot create " + path);
    putU32(out, (uint32_t)labels.width);
    putU32(out, (uint32_t)labels.height);
    out.write(reinterpret_cast<const char*>(labels.labels.data()), labels.labels.size() * 4);
}

void ImageIO::writeGrayPgm(const std::string& path, const Channel& ch, float vmin, float vmax) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("ImageIO: cannot create " + path);
    out << "P5\n" << ch.width << " " << ch.height << "\n255\n";
    const float range = (vmax > vmin) ? (vmax - vmin) : 1.0f;
    for (float v : ch.pixels) {
        float t = (v - vmin) / range;
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        out.put((char)(t * 255.0f + 0.5f));
    }
}

} // namespace ict
