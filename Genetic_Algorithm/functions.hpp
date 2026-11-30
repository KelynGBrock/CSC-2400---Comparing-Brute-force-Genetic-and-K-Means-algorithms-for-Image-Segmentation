/*
Kristoffer Hawkersmith
Genetic Algorithim Image Segmentation Functions
11/15/26
Holds the functions used in the program
*/
#pragma once

#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <vector>
#include <chrono>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
using namespace std;

using Color = array<float, 3>;  //Creating a special array under the name of Color to hold R,G,B values

struct Image
{
    int width = 0, height = 0;
    vector<unsigned char> data;
};

struct Chromosome
{
    vector<Color> centroids;
    double fitness = 0.0;
};

bool load_image(const string& path, Image& img)  //Just converting the image into something readable by the computer
{
    int channels_in_file;
    unsigned char* pixels = stbi_load(path.c_str(), &img.width, &img.height, &channels_in_file, 3);
    if(pixels == nullptr)
    {
        cout << "Could not load " << path << ": " << stbi_failure_reason() << endl;
        return false;
    }
    img.data.assign(pixels, pixels + static_cast<size_t>(img.width) * img.height * 3);
    stbi_image_free(pixels);
    return true;
}

bool save_image(const string& path, const Image& img)  //Creates the new image
{
    string ext = path.substr(path.find_last_of('.') + 1);
    for (char& ch : ext) ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));

    int ok = 0;
    if (ext == "png")
    {
        ok = stbi_write_png(path.c_str(), img.width, img.height, 3, img.data.data(), img.width * 3);
    }
    else if (ext == "jpg" || ext == "jpeg")
    {
        ok = stbi_write_jpg(path.c_str(), img.width, img.height, 3, img.data.data(), 95);
    }
    else
    {
        cout << "Output file must end in .png, .jpg, or .jpeg\n";
    }
    return ok != 0;
}

float dist_sq(const Color& a, const Color& b)
{
    float dr = a[0] - b[0], dg = a[1] - b[1], db = a[2] - b[2];
    return dr * dr + dg * dg + db * db;
}

int nearest(const Color& px, const vector<Color> centroids, float& best_d)
{
    int best = 0;
    best_d = dist_sq(px, centroids[0]);
    for (size_t k = 1; k < centroids.size(); k++)
    {
        float d = dist_sq(px, centroids[k]);
        if (d < best_d)
        {
            best_d = d;
            best = static_cast<int>(k);
        }
    }
    return best;
}

double evaluate(const vector<Color>& sample, const vector<Color>& centroids)
{
    double total = 0.0;
    for ( const Color& px : sample)
    {
        float d;
        nearest(px, centroids, d);
        total += d;
    }
    return -total / sample.size();
}