#include "SceneExport.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <locale>
#include <memory>
#include <vector>

std::optional<Rectangle> SceneContentBounds(Image capture) {
    if (!capture.data || capture.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) return std::nullopt;
    const auto* source = static_cast<const unsigned char*>(capture.data);
    int left = capture.width, right = -1, bottom = capture.height, top = -1;
    for (int y = 0; y < capture.height; ++y) {
        const auto* row = source + static_cast<std::size_t>(y) * capture.width * 4;
        for (int x = 0; x < capture.width; ++x) {
            if (row[x * 4 + 3] == 0) continue;
            left = std::min(left, x);
            right = std::max(right, x);
            bottom = std::min(bottom, y);
            top = std::max(top, y);
        }
    }
    if (right < left) return std::nullopt;
    return Rectangle{static_cast<float>(left), static_cast<float>(capture.height - 1 - top),
                     static_cast<float>(right - left + 1), static_cast<float>(top - bottom + 1)};
}

namespace {
struct CroppedImage {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> rgb;
};

CroppedImage CropOnWhite(Image capture, int scale, int paddingPercent) {
    const auto bounds = SceneContentBounds(capture);
    if (!bounds) return {};
    const auto* source = static_cast<const unsigned char*>(capture.data);
    const int left = static_cast<int>(bounds->x);
    const int right = left + static_cast<int>(bounds->width) - 1;
    const int top = capture.height - 1 - static_cast<int>(bounds->y);
    const int bottom = top - static_cast<int>(bounds->height) + 1;

    // Align to whole output pixels, then add the margin outside the captured bounds.
    const int contentWidth = right / scale - left / scale + 1;
    const int contentHeight = top / scale - bottom / scale + 1;
    const int padding = (std::max(contentWidth, contentHeight) * paddingPercent + 99) / 100;
    const int width = contentWidth + 2 * padding;
    const int height = contentHeight + 2 * padding;
    CroppedImage result{width, height, std::vector<unsigned char>(static_cast<std::size_t>(width) * height * 3, 255)};
    const int firstSourceRow = (top / scale + 1) * scale - 1;
    const int firstSourceColumn = left / scale * scale;
    const unsigned samples = scale * scale;
    for (int y = 0; y < contentHeight; ++y) {
        for (int x = 0; x < contentWidth; ++x) {
            std::array<unsigned, 4> sum{};
            for (int sy = 0; sy < scale; ++sy) {
                const auto row = static_cast<std::size_t>(firstSourceRow - (y * scale + sy));
                for (int sx = 0; sx < scale; ++sx) {
                    const auto index = (row * capture.width + firstSourceColumn + x * scale + sx) * 4;
                    for (int channel = 0; channel < 4; ++channel) sum[channel] += source[index + channel];
                }
            }
            const auto index = (static_cast<std::size_t>(y + padding) * width + x + padding) * 3;
            for (int channel = 0; channel < 3; ++channel) {
                // RGB already contains the contribution from the molecule, weighted by alpha.
                const unsigned onWhite = sum[channel] + 255 * samples - sum[3];
                result.rgb[index + channel] = std::min(255u, (onWhite + samples / 2) / samples);
            }
        }
    }
    return result;
}

bool WritePdf(const std::string& path, const CroppedImage& image) {
    const auto& [width, height, rgb] = image;
    std::ofstream out(path, std::ios::binary);
    out.imbue(std::locale::classic());
    if (!out) return false;
    std::array<std::streamoff, 6> offsets{};
    auto startObject = [&](int id) {
        offsets[id] = out.tellp();
        out << id << " 0 obj\n";
    };
    out << "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
    startObject(1);
    out << "<< /Type /Catalog /Pages 2 0 R >>\nendobj\n";
    startObject(2);
    out << "<< /Type /Pages /Kids [3 0 R] /Count 1 >>\nendobj\n";
    const auto pageWidth = std::to_string(width * 72.0 / 600.0);
    const auto pageHeight = std::to_string(height * 72.0 / 600.0);
    startObject(3);
    out << "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " << pageWidth << ' ' << pageHeight
        << "] /Resources << /XObject << /Scene 5 0 R >> >> /Contents 4 0 R >>\nendobj\n";
    const std::string draw = "q\n" + pageWidth + " 0 0 " + pageHeight + " 0 0 cm\n/Scene Do\nQ\n";
    startObject(4);
    out << "<< /Length " << draw.size() << " >>\nstream\n" << draw << "endstream\nendobj\n";

    auto writeImage = [&]() {
        int size = 0;
        std::unique_ptr<unsigned char, decltype(&MemFree)> compressed(
            CompressData(rgb.data(), static_cast<int>(rgb.size()), &size), MemFree);
        if (!compressed || size <= 0) return false;

        // Raylib supplies raw DEFLATE. PDF's FlateDecode expects a zlib wrapper and Adler-32.
        std::uint32_t a = 1, b = 0;
        for (unsigned char value : rgb) {
            a = (a + value) % 65521;
            b = (b + a) % 65521;
        }
        const unsigned char header[]{0x78, 0x9C};
        const unsigned char checksum[]{static_cast<unsigned char>(b >> 8), static_cast<unsigned char>(b),
                                       static_cast<unsigned char>(a >> 8), static_cast<unsigned char>(a)};
        startObject(5);
        out << "<< /Type /XObject /Subtype /Image /Width " << width << " /Height " << height
            << " /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /FlateDecode";
        out << " /Length " << size + sizeof(header) + sizeof(checksum) << " >>\nstream\n";
        out.write(reinterpret_cast<const char*>(header), sizeof(header));
        out.write(reinterpret_cast<const char*>(compressed.get()), size);
        out.write(reinterpret_cast<const char*>(checksum), sizeof(checksum));
        out << "\nendstream\nendobj\n";
        return static_cast<bool>(out);
    };
    if (!writeImage()) return false;

    const auto xref = out.tellp();
    out << "xref\n0 " << offsets.size() << "\n0000000000 65535 f \n";
    for (std::size_t i = 1; i < offsets.size(); ++i)
        out << std::setfill('0') << std::setw(10) << offsets[i] << " 00000 n \n";
    out << "trailer\n<< /Size " << offsets.size() << " /Root 1 0 R >>\nstartxref\n" << xref << "\n%%EOF\n";
    out.close();
    return static_cast<bool>(out);
}
}

bool WriteSceneExport(Image capture, int sampleScale, const std::string& path, SceneExportFormat format,
                      int paddingPercent) {
    if (!capture.data || capture.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 ||
        sampleScale < 1 || capture.width % sampleScale != 0 || capture.height % sampleScale != 0) return false;
    auto crop = CropOnWhite(capture, sampleScale, std::clamp(paddingPercent, 0, 25));
    if (crop.rgb.empty()) return false;
    const Image result{crop.rgb.data(), crop.width, crop.height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8};
    if (format == SceneExportFormat::Png) return ExportImage(result, path.c_str());
    return WritePdf(path, crop);
}
