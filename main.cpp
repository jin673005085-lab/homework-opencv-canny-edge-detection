#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using Segment = cv::Vec4i;
using Boundaries = std::array<Segment, 2>;

static cv::Mat cannyEdges(const cv::Mat& image) {
    cv::Mat gray, edges;
    cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(gray, gray, {5, 5}, 1.4);
    cv::Canny(gray, edges, 50, 150, 3, true);
    return edges;
}

static double yAt(const Segment& segment, int x) {
    const double slope = double(segment[3] - segment[1]) / (segment[2] - segment[0]);
    return segment[1] + slope * (x - segment[0]);
}

static std::optional<Boundaries> findBoundaries(const cv::Mat& edges) {
    const int minSpan = std::max(12, edges.cols / 5);
    std::vector<Segment> lines;
    cv::HoughLinesP(edges, lines, 1, CV_PI / 180, std::max(12, edges.cols / 15),
                    minSpan, std::max(4, edges.cols / 50));

    std::vector<Segment> horizontal;
    for (auto line : lines) {
        if (line[0] > line[2]) line = {line[2], line[3], line[0], line[1]};
        const int span = line[2] - line[0];
        if (span >= minSpan && std::abs(line[3] - line[1]) <= span * std::tan(CV_PI / 6)) {
            horizontal.push_back(line);
        }
    }

    // shortcut: assumes one object with two prominent near-horizontal sides; restrict the ROI in clutter.
    std::optional<Boundaries> best;
    double bestScore = 0;
    const int minSeparation = std::max(6, edges.rows / 25);
    for (std::size_t i = 0; i < horizontal.size(); ++i) {
        const auto& a = horizontal[i];
        for (std::size_t j = i + 1; j < horizontal.size(); ++j) {
            const auto& b = horizontal[j];
            const int left = std::max(a[0], b[0]);
            const int right = std::min(a[2], b[2]);
            const int overlap = right - left;
            if (overlap < minSpan / 2) continue;

            const double gapLeft = yAt(b, left) - yAt(a, left);
            const double gapRight = yAt(b, right) - yAt(a, right);
            const double gap = gapLeft > 0 ? std::min(gapLeft, gapRight)
                                           : -std::max(gapLeft, gapRight);
            if (gap < minSeparation) continue;

            // Favor pairs that span more of the object over two lines inside it.
            const double score = overlap * gap;
            if (score <= bestScore) continue;
            bestScore = score;
            best = gapLeft > 0 ? Boundaries{a, b} : Boundaries{b, a};
        }
    }
    return best;
}

static std::vector<Segment> findStraightEdges(const cv::Mat& edges) {
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(edges, contours, cv::RETR_LIST, cv::CHAIN_APPROX_NONE);
    const int minLength = std::max(10, std::min(edges.cols, edges.rows) / 12);
    std::vector<Segment> lines;
    for (const auto& contour : contours) {
        // shortcut: a long shallow arc can fit within about one pixel; use curvature fitting if it must be rejected.
        std::vector<cv::Point> corners;
        cv::approxPolyDP(contour, corners, 1.05, true);
        for (std::size_t i = 0; i < corners.size(); ++i) {
            const auto& a = corners[i];
            const auto& b = corners[(i + 1) % corners.size()];
            const cv::Point direction = b - a;
            const double length = cv::norm(direction);
            if (length < minLength) continue;
            if (length < 2 * minLength && corners.size() >= 4) {
                const cv::Point before = a - corners[(i + corners.size() - 1) % corners.size()];
                const cv::Point after = corners[(i + 2) % corners.size()] - b;
                const double turnIn = std::atan2(before.cross(direction), before.ddot(direction));
                const double turnOut = std::atan2(direction.cross(after), direction.ddot(after));
                // Successive small turns in the same direction indicate a rounded corner.
                if (turnIn * turnOut > 0 && std::min(std::abs(turnIn), std::abs(turnOut)) >= CV_PI / 12 &&
                    std::max(std::abs(turnIn), std::abs(turnOut)) <= CV_PI / 3) continue;
            }
            lines.emplace_back(a.x, a.y, b.x, b.y);
        }
    }
    return lines;
}

static std::array<cv::Point, 2> extendToBorder(const Segment& segment, cv::Size size) {
    cv::Point2l left(0, std::llround(yAt(segment, 0)));
    cv::Point2l right(size.width - 1, std::llround(yAt(segment, size.width - 1)));
    // Clip the extended line, never clamp y independently (that would change its slope).
    if (!cv::clipLine(cv::Size2l(size.width, size.height), left, right)) {
        throw std::runtime_error("Detected boundary does not intersect the image.");
    }
    return {cv::Point(left), cv::Point(right)};
}

static cv::Mat readImage(const fs::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto size = input.tellg();
    if (size <= 0 || size > std::numeric_limits<int>::max()) {
        throw std::runtime_error("Cannot read input image, or its file size is unsupported.");
    }
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), size)) {
        throw std::runtime_error("Cannot read the complete input image.");
    }
    cv::Mat image = cv::imdecode(bytes, cv::IMREAD_COLOR);
    if (image.empty()) throw std::runtime_error("Unsupported or damaged input image.");
    return image;
}

static void writePng(const fs::path& path, const cv::Mat& image) {
    if (path.extension() != ".png") throw std::runtime_error("Output filename must end in .png.");
    std::vector<unsigned char> bytes;
    if (!cv::imencode(".png", image, bytes)) throw std::runtime_error("PNG encoding failed.");
#ifdef _WIN32
    auto* file = _wfopen(path.c_str(), L"wbx");
#else
    auto* file = std::fopen(path.c_str(), "wbx");
#endif
    if (!file) throw std::runtime_error("Cannot create output. Check the directory and use a new filename.");
    const auto written = std::fwrite(bytes.data(), 1, bytes.size(), file);
    const int closed = std::fclose(file);
    if (written != bytes.size() || closed != 0) {
        std::error_code error;
        fs::remove(path, error);
        throw std::runtime_error(error ? "PNG write failed; output may be incomplete." : "PNG write failed.");
    }
}

static void selfTest() {
    cv::Mat image(220, 320, CV_8UC3, cv::Scalar::all(0));
    if (findBoundaries(cannyEdges(image))) throw std::runtime_error("Blank image produced boundaries.");
    const std::vector<cv::Point> polygon{{55, 49}, {265, 91}, {265, 163}, {55, 121}};
    cv::fillConvexPoly(image, polygon, cv::Scalar::all(255));
    cv::line(image, {60, 85}, {260, 125}, cv::Scalar::all(0), 3);
    const auto edges = cannyEdges(image);
    const auto pair = findBoundaries(edges);
    const auto straight = findStraightEdges(edges);
    const auto hasSide = [&](int x) {
        return std::any_of(straight.begin(), straight.end(), [x](const Segment& line) {
            return std::abs(line[0] - x) <= 2 && std::abs(line[2] - x) <= 2 &&
                   std::abs(line[1] - line[3]) >= 60;
        });
    };
    if (!hasSide(55) || !hasSide(265) ||
        std::none_of(straight.begin(), straight.end(), [](const Segment& line) {
            return std::abs(line[2] - line[0]) >= 190;
        })) {
        throw std::runtime_error("Straight-edge test missed either the long or the crosswise sides.");
    }
    cv::Mat circleImage(image.size(), CV_8UC3, cv::Scalar::all(0));
    cv::circle(circleImage, {160, 110}, 28, cv::Scalar::all(255), cv::FILLED);
    if (!findStraightEdges(cannyEdges(circleImage)).empty()) {
        throw std::runtime_error("A circular boundary was mistaken for a straight edge.");
    }
    if (!pair) throw std::runtime_error("Sloped test edges were not detected.");
    for (int i = 0; i < 2; ++i) {
        const auto [left, right] = extendToBorder((*pair)[i], image.size());
        if (left.x != 0 || right.x != 319 || std::abs(left.y - (38 + i * 72)) > 3 ||
            std::abs(right.y - (102 + i * 72)) > 3) {
            throw std::runtime_error("Test edges were incorrectly ordered or extended.");
        }
    }
    const auto clipped = extendToBorder({55, 10, 265, 73}, image.size());
    if (clipped[0].y != 0 || std::abs(clipped[0].x - 22) > 2 || clipped[1].x != 319) {
        throw std::runtime_error("Extended edge was not clipped to the top border.");
    }
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    try {
        if (argc == 2 && fs::path(argv[1]) == "--self-test") {
            selfTest();
            std::cout << "Outer and straight edge checks passed.\n";
            return 0;
        }
        const fs::path mode = argc > 1 ? fs::path(argv[1]) : fs::path();
        const bool outerMode = mode == "--outer";
        const bool straightMode = mode == "--straight";
        if ((outerMode && argc != 5) || (straightMode && argc != 4) ||
            (!outerMode && !straightMode && (argc < 3 || argc > 4))) {
            std::cerr << "Usage: canny_edges --outer INPUT RESULT.png EDGES.png\n"
                         "       canny_edges --straight INPUT RESULT.png\n"
                         "       canny_edges INPUT RESULT.png [EDGES.png]\n";
            return 2;
        }
        const int inputIndex = outerMode || straightMode ? 2 : 1;
        auto image = readImage(argv[inputIndex]);
        const auto edges = cannyEdges(image);
        if (straightMode) {
            const auto lines = findStraightEdges(edges);
            if (lines.empty()) throw std::runtime_error("Could not find straight edges.");
            for (const auto& line : lines) {
                cv::line(image, {line[0], line[1]}, {line[2], line[3]}, {0, 220, 255}, 1, cv::LINE_AA);
            }
        } else {
            if (argc == inputIndex + 3) writePng(argv[inputIndex + 2], edges);
            const auto pair = findBoundaries(edges);
            if (!pair) throw std::runtime_error("Could not find two distinct, near-horizontal boundaries.");

            const std::array<cv::Scalar, 2> colors{cv::Scalar(0, 0, 255), cv::Scalar(0, 255, 0)};
            for (int i = 0; i < 2; ++i) {
                const auto [left, right] = extendToBorder((*pair)[i], image.size());
                cv::line(image, left, right, colors[i], 2, cv::LINE_AA);
                std::cout << (i == 0 ? "Upper: " : "Lower: ") << left << " -> " << right << '\n';
            }
        }
        writePng(argv[inputIndex + 1], image);
        std::cout << "Saved result PNG.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
