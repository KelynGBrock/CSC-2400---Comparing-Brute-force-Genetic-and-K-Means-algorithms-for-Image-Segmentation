

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

using namespace std;

// ---------------------------------------------------------------------
// A color with red, green, blue values from 0 to 255
// ---------------------------------------------------------------------
struct Color {
    double r = 0, g = 0, b = 0;
};

// reading a ppm a very simple image typr

// Skip spaces and comment lines  in a PPM header
void skipSpacesAndComments(ifstream& in) {
    while (true) {
        int c = in.peek();
        if (c == '#') {
            string ignored;
            getline(in, ignored);
        } else if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
            in.get();
        } else {
            return;
        }
    }
}

// Reads a P3 (text) or P6 (binary) PPM file. Returns false if it fails.
bool readPPM(const string& path, int& width, int& height, vector<Color>& pixels) {
    ifstream in(path, ios::binary);
    if (!in) return false;

    string magic;
    in >> magic;
    if (magic != "P3" && magic != "P6") return false;

    int maxValue = 255;
    skipSpacesAndComments(in);
    in >> width;
    skipSpacesAndComments(in);
    in >> height;
    skipSpacesAndComments(in);
    in >> maxValue;

    pixels.assign(width * height, Color());

    if (magic == "P3") {                       // text version: numbers in the file
        for (Color& p : pixels) {
            int r, g, b;
            in >> r >> g >> b;
            p.r = r * 255.0 / maxValue;
            p.g = g * 255.0 / maxValue;
            p.b = b * 255.0 / maxValue;
        }
    } else {                                   // binary version: raw bytes
        in.get();                              // single whitespace after header
        for (Color& p : pixels) {
            unsigned char rgb[3];
            in.read(reinterpret_cast<char*>(rgb), 3);
            p.r = rgb[0] * 255.0 / maxValue;
            p.g = rgb[1] * 255.0 / maxValue;
            p.b = rgb[2] * 255.0 / maxValue;
        }
    }
    return static_cast<bool>(in);
}

// A small built-in picture so you can test without any image file:
// any image bigger than 20 pixesl with more than 3 roups will take FOREVER to run
// a red stripe, a green stripe, and a blue stripe, with slight variations to ensure it actually works
vector<Color> makeSampleImage(int width, int height) {
    vector<Color> pixels(width * height);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            Color c;
            int stripe = x * 3 / width;                 // 0, 1, or 2
            if (stripe == 0) c = {200, 40, 40};         // redy
            if (stripe == 1) c = {40, 200, 60};         // greeny
            if (stripe == 2) c = {40, 60, 200};         // blueyey
            double wobble = ((x * 7 + y * 13) % 5) * 6; // small repeatable noise for testing purposes
            c.r += wobble;
            c.g += wobble;
            c.b += wobble;
            pixels[y * width + x] = c;
        }
    }
    return pixels;
}

//SHRINKING THE IMAGE
// brute force can only handle about 20 pixels any more than that the runtime becomes very long
// each new pixel is averaged out over the block of old pixesls it covered
vector<Color> shrinkImage(const vector<Color>& src, int srcW, int srcH,
                          int newW, int newH) {
    vector<Color> result(newW * newH);
    for (int ny = 0; ny < newH; ny++) {
        for (int nx = 0; nx < newW; nx++) {
            // The block of source pixels that this new pixel covers
            int x0 = nx * srcW / newW;
            int x1 = max(x0 + 1, (nx + 1) * srcW / newW);
            int y0 = ny * srcH / newH;
            int y1 = max(y0 + 1, (ny + 1) * srcH / newH);

            Color total;
            int count = 0;
            for (int y = y0; y < y1; y++) {
                for (int x = x0; x < x1; x++) {
                    total.r += src[y * srcW + x].r;
                    total.g += src[y * srcW + x].g;
                    total.b += src[y * srcW + x].b;
                    count++;
                }
            }
            result[ny * newW + nx] = {total.r / count, total.g / count, total.b / count};
        }
    }
    return result;
}

// THE BRUTE-FORCE SEARCH
// For each group we keep a running total, so we never have to re-scan the whole image when a pixel is added or removed.
struct Group {
    int count = 0;                 // how many pixels are in the group
    double sumR = 0, sumG = 0, sumB = 0;   // total color of those pixels
};

class BruteForce {
public:
    BruteForce(const vector<Color>& pixels, int k)
        : pixels_(pixels), k_(k), groups_(k),
          current_(pixels.size(), 0), best_(pixels.size(), 0) {
        // Sum of (color squared) over all pixels; used by the SSE formula.
        for (const Color& p : pixels_)
            totalSquares_ += p.r * p.r + p.g * p.g + p.b * p.b;
    }

    void run() { tryPixel(0, 0); }

    const vector<int>& bestLabels() const { return best_; }
    double bestScore() const { return bestScore_; }
    long long groupingsChecked() const { return checked_; }

private:
    const vector<Color>& pixels_;
    int k_;
    vector<Group> groups_;
    vector<int> current_;          // group number of each pixel in this attempt
    vector<int> best_;             // best grouping found so far
    double bestScore_ = numeric_limits<double>::infinity();
    double totalSquares_ = 0;
    long long checked_ = 0;

    // Score the current grouping.
    // SSE = (sum of squares of all pixels) - sum over groups of (group color total)^2 / (pixels in group)
  
    double score() const {
        double sse = totalSquares_;
        for (const Group& g : groups_) {
            if (g.count == 0) continue;
            double squaredTotal = g.sumR * g.sumR + g.sumG * g.sumG + g.sumB * g.sumB;
            sse -= squaredTotal / g.count;
        }
        return sse;
    }

    // Decide the group for pixel number i then move on to the next pixel.
    // groupsUsed = how many different groups have been used so far.
    // A pixel may join any group already in use, or start ONE new group.
    // Starting group 2 before group 1 would only rename the same
    //  grouping, so we skip those duplicates.
    void tryPixel(int i, int groupsUsed) {
        // Base case: every pixel has a group, so score this grouping.
        if (i == static_cast<int>(pixels_.size())) {
            checked_++;
            double s = score();
            if (s < bestScore_) {
                bestScore_ = s;
                best_ = current_;
            }
            return;
        }

        int choices = min(groupsUsed + 1, k_);
        for (int g = 0; g < choices; g++) {
            // Put pixel i in group g 
            current_[i] = g;
            groups_[g].count++;
            groups_[g].sumR += pixels_[i].r;
            groups_[g].sumG += pixels_[i].g;
            groups_[g].sumB += pixels_[i].b;

            //try all options for the remaining pixels
            tryPixel(i + 1, max(groupsUsed, g + 1));

            // then take pixel i back out (undo) before trying the next group.
            groups_[g].count--;
            groups_[g].sumR -= pixels_[i].r;
            groups_[g].sumG -= pixels_[i].g;
            groups_[g].sumB -= pixels_[i].b;
        }
    }
};


///SAVING THE RESULT AS A .bmp PICTURE
// Write a 32-bit number into 4 bytes
// Disclosure i did use AI for this part i could not figure out how to do this formatting properly
void put32(unsigned char* where, unsigned int value) {
    where[0] = value & 0xFF;
    where[1] = (value >> 8) & 0xFF;
    where[2] = (value >> 16) & 0xFF;
    where[3] = (value >> 24) & 0xFF;
}

void saveBMP(const string& path, int width, int height, const vector<Color>& pixels) {
    int rowBytes = (width * 3 + 3) / 4 * 4;    // each row is padded to a multiple of 4
    int imageBytes = rowBytes * height;

    unsigned char header[54] = {0};
    header[0] = 'B';
    header[1] = 'M';
    put32(header + 2, 54 + imageBytes);        // total file size
    put32(header + 10, 54);                    // where the pixel data starts
    put32(header + 14, 40);                    // size of the info header
    put32(header + 18, width);
    put32(header + 22, height);
    header[26] = 1;                            // color planes
    header[28] = 24;                           // bits per pixel
    put32(header + 34, imageBytes);

    ofstream out(path, ios::binary);
    out.write(reinterpret_cast<char*>(header), 54);

    vector<unsigned char> row(rowBytes, 0);
    for (int y = height - 1; y >= 0; y--) {    // BMP stores the bottom row first
        for (int x = 0; x < width; x++) {
            const Color& c = pixels[y * width + x];
            row[x * 3 + 0] = static_cast<unsigned char>(clamp(c.b, 0.0, 255.0));
            row[x * 3 + 1] = static_cast<unsigned char>(clamp(c.g, 0.0, 255.0));
            row[x * 3 + 2] = static_cast<unsigned char>(clamp(c.r, 0.0, 255.0));
        }
        out.write(reinterpret_cast<char*>(row.data()), rowBytes);
    }
}

// Build one big picture original on the left, segmentation map on the right.
// Each tiny pixel is drawn as a block so it is easy to see.
void saveComparison(const string& path, int w, int h,
                    const vector<Color>& original, const vector<Color>& grouped) {
    const int SCALE = 60;
    const int GAP = 20;
    int panelW = w * SCALE;
    int panelH = h * SCALE;
    int totalW = panelW * 2 + GAP;

    vector<Color> canvas(totalW * panelH, Color{255, 255, 255});   // white background
    for (int y = 0; y < panelH; y++) {
        for (int x = 0; x < panelW; x++) {
            int source = (y / SCALE) * w + (x / SCALE);
            canvas[y * totalW + x] = original[source];
            canvas[y * totalW + panelW + GAP + x] = grouped[source];
        }
    }
    saveBMP(path, totalW, panelH, canvas);
}

//  ask the user for a whole number (keeps asking until valid)

int askForNumber(const string& question, int minimum) {
    while (true) {
        cout << question;
        string line;
        getline(cin, line);
        try {
            size_t used = 0;
            int value = stoi(line, &used);
            if (used == line.size() && value >= minimum) return value;
        } catch (...) {
            // not a number: fall through and ask again
        }
        cout << "  Please enter a whole number that is at least " << minimum << ".\n";
    }
}


// MAIN "ITS ALL COMING TOGETHER"

int main(int argc, char** argv) {
    int width, height, k;
    string imagePath;                      // empty means use the built-in sample

    if (argc >= 4) {
        // Settings given on the command line
        width = stoi(argv[1]);
        height = stoi(argv[2]);
        k = stoi(argv[3]);
        if (argc >= 5) imagePath = argv[4];
        if (width < 1 || height < 1 || k < 1) {
            cout << "WIDTH, HEIGHT and K must all be at least 1\n";
            return 1;
        }
    } else {
        // No arguments then ask the user
        cout << "Brute-force image segmentation\n"
             << "(Brute force is only practical for about 20 pixels or fewer.)\n\n";
        width = askForNumber("Width in pixels (e.g. 4): ", 1);
        height = askForNumber("Height in pixels (e.g. 5): ", 1);
        k = askForNumber("Number of groups K (e.g. 3): ", 1);
        cout << "Image file (.ppm), or press Enter to use the built-in sample: ";
        getline(cin, imagePath);
        cout << "\n";
    }
    int numPixels = width * height;

    // Get the pixels from a file if given otherwise use the built-in sample.
    vector<Color> pixels;
    if (!imagePath.empty()) {
        int srcW, srcH;
        vector<Color> bigImage;
        if (!readPPM(imagePath, srcW, srcH, bigImage)) {
            cout << "Could not read " << imagePath << " (it must be a P3 or P6 .ppm file)\n";
            return 1;
        }
        pixels = shrinkImage(bigImage, srcW, srcH, width, height);
    } else {
        pixels = makeSampleImage(width, height);
    }

    if (k > 8) {
        cout << "Note: only 8 distinct display colors are defined; colors will repeat.\n";
    }
    if (numPixels > 20) {
        cout << "Warning: " << numPixels << " pixels is a lot for brute force.\n"
             << "It may take a very long time. Try 20 or fewer.\n";
    }

    // Run the search and time it
    BruteForce solver(pixels, k);
    auto start = chrono::steady_clock::now();
    solver.run();
    auto stop = chrono::steady_clock::now();
    double seconds = chrono::duration<double>(stop - start).count();

    // Draw the segmentation: every group gets its own bright, easy-to-tell-apart
    // color, so the picture shows WHICH pixels were put together.
    const Color palette[8] = {
        {230, 60, 60},   // red
        {60, 190, 90},   // green
        {60, 110, 230},  // blue
        {240, 200, 50},  // yellow
        {170, 90, 210},  // purple
        {250, 140, 40},  // orange
        {50, 200, 210},  // teal
        {120, 120, 120}  // gray
    };
    vector<Color> grouped(numPixels);
    for (int i = 0; i < numPixels; i++) {
        grouped[i] = palette[solver.bestLabels()[i] % 8];
    }

    // Report and save.
    cout << "Pixels:               " << numPixels << "\n"
         << "Groups (K):           " << k << "\n"
         << "Groupings checked:    " << solver.groupingsChecked() << "\n"
         << "Best SSE (optimal):   " << solver.bestScore() << "\n"
         << "Time (seconds):       " << seconds << "\n"
         << "Group of each pixel:  ";
    for (int g : solver.bestLabels()) cout << g << ' ';
    cout << "\n";

    saveComparison("result.bmp", width, height, pixels, grouped);
    cout << "Saved result.bmp (left = original, right = segmentation)\n";
    return 0;
}
