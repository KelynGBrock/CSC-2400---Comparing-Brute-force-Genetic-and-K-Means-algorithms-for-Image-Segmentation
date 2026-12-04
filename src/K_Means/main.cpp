/* 
K Means Algorithm
Everett Patterson
November 22nd, 2026

This segments the image using the k means algo into several 
color regions, and then recombine a fully segmented image, 
along with SSE, (Sum of Squared Errors).

*/


#include <iostream>
#include <vector>
#include <cmath>
#include <random>
#include <limits>
#include <chrono>
#include <sstream>
#include <string>
using namespace std;

//these were found online to help with loading images

//loads image
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

//writes to the image
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

//each pixel has an rgb value
struct pixel_val {
    float r;
    float g;
    float b;
};

//find the distance squared within 3d space, here with rgb values between two colors
float distanceSqr(const pixel_val& p, const pixel_val& c)
{
    float distSqr;
    float r_dist;
    float r_dist_sqr;
    float g_dist;
    float g_dist_sqr;
    float b_dist;
    float b_dist_sqr;

    // run the equation: d^2 = (pixel_red - centroid_red)^2 + (pixel_green - ...
    r_dist = (p.r - c.r);
    r_dist_sqr = ((r_dist)* (r_dist));
    g_dist = (p.g - c.g);
    g_dist_sqr = ((g_dist)* (g_dist));
    b_dist = (p.b - c.b);
    b_dist_sqr = ((b_dist)* (b_dist));
    distSqr = (r_dist_sqr+g_dist_sqr+b_dist_sqr);

    return distSqr;
}

//runs the algorithm, returns sse, fills in centroids and assignments
double kMeans(const vector<pixel_val>& pixels, int k, vector<pixel_val>& centroids, vector<int>& assignments)
{
    int numPixels = pixels.size();
    float distance;
    int maxIterations = 100;
    float tolerance = 0.01f;
    double SSE = 0.0;

    centroids.resize(k);

    // random number generation for starter centroids
    random_device rd;
    mt19937 gen(rd());
    uniform_int_distribution<int> dist(0, numPixels - 1);

    //assign random centroids
    for (int i=0; i<k; i++){
        int random_pixel = dist(gen);
        centroids[i] = pixels[random_pixel];
    };


    assignments.resize(numPixels);

    for (int iteration = 0; iteration < maxIterations; iteration++)
    {
        vector<pixel_val> oldCentroids = centroids; //save the old centroids

        //assignment loop.  
        //assign each pixel to the nearest centroid
        for (int i = 0; i < numPixels; i++)
        {
            float minDistance = numeric_limits<float>::infinity();
            int closestCentroid = 0;

            for (int j = 0; j < k; j++)
            {
                distance = distanceSqr(pixels[i], centroids[j]);
                if (distance < minDistance)
                {
                    minDistance = distance;
                    closestCentroid = j;
                }
            }
            assignments[i] = closestCentroid;
        }

        vector<pixel_val> sums(k);
        vector<int> counts(k, 0);

        //accumulator loop
        //adds the color values and number of pixels in each cluster
        for (int i = 0; i < numPixels; i++)
        {
            int cluster = assignments[i];
            sums[cluster].r += pixels[i].r;
            sums[cluster].g += pixels[i].g;
            sums[cluster].b += pixels[i].b;
            ++counts[cluster];
        }

        //centroid relocater
        //divides the above sums by the number of pixels to find the average values
        for (int j = 0; j < k; j++)
        {
            if (counts[j] > 0)
            {
                centroids[j].r = (sums[j].r) / (counts[j]);
                centroids[j].g = (sums[j].g) / (counts[j]);
                centroids[j].b = (sums[j].b) / (counts[j]);
            }
        }

        //relocate centroids,  
        //end if movement is too low, ie, the centroids don't move much anymore
        float maxMovement = 0.0f;
        for (int j = 0; j < k; j++)
        {
            float move = distanceSqr(oldCentroids[j], centroids[j]);
            if (maxMovement < (move)){
                maxMovement = move;
            }
        }

        //
        if (maxMovement < tolerance * tolerance)
        {
            break;
        }
    }

    //add each pixel's squared distance from it's assigned centroid
    for (int i = 0; i < numPixels; i++)
    {
        int cluster = assignments[i];
        SSE += distanceSqr(pixels[i], centroids[cluster]);
    }

    return SSE;
}

// this selects the K whose SSE point has the greatest distance from the line between the first and last point
// 
int findElbow(const vector<double>& SSE_values, int minK, int maxK)
{
    int bestK = minK;
    double maxDistance = 0.0;

    for (int k = minK; k <= maxK; k++)
    {
        //scale the x and y
        double x = static_cast<double>(k - minK) / (maxK - minK);
        double y = static_cast<double>(SSE_values[k] - SSE_values[maxK]) / (SSE_values[minK] - SSE_values[maxK]);
        double d = abs((x+y-1)/(sqrt(2)));

        if (maxDistance < d)
        {
            maxDistance = d;
            bestK = k;
        }
    }

    return bestK;
}

//main function :)
int main()
{

    int bestK = 0;

    //user can select the mode for k selection, auto, using the elbow method, or manual input
    string mode;
    while (mode != "a" && mode != "m")
    {
        cout << "Choose automatic or manual K (a/m): ";
        if (!getline(cin, mode))
        {
            return 1;
        }
        //if no valid input, try again
        if (mode != "a" && mode != "m")
        {
            cerr << "Enter a for automatic or m for manual.\n";
        }
    }

    //manual mode
    if (mode == "m")
    {
        while (true)
        {
            cout << "Enter K: ";
            string line;
            if (!getline(cin, line))
            {
                return 1;
            }

            istringstream input(line);
            char extra;
            if ((input >> bestK) && bestK > 0 && !(input >> extra))
            {
                break;
            }
            cerr << "K must be a positive integer.\n";
        }
    }

    //start total runtime timer
    auto totalStart = chrono::steady_clock::now();

    int width;
    int height;
    int channels;
    // int k = 10;
    int minK = 1;
    int maxK = 20;

    //saves the dimensions of the image
    unsigned char* image = stbi_load(
        "Vandercat.png", &width, &height, &channels, 3
    );

    //if image can't load, give error msg
    if (image == nullptr)
    {
        cerr << "Failed to load image: " << stbi_failure_reason() << "\n";
        return 1;
    }

    //define the area
    int numPixels = width * height;
    if (bestK > numPixels)
    {
        stbi_image_free(image);
        cerr << "K cannot exceed the number of pixels (" << numPixels << ").\n";
        return 1;
    }

    vector<pixel_val> pixels(numPixels);

    for (int i = 0; i < numPixels; i++)
    {
        pixels[i].r = image[3*i];
        pixels[i].g = image[3*i + 1];
        pixels[i].b = image[3*i + 2];
    }

    //for debugging, print the image dimensions
    cout << "Width: " << width << "\n";
    cout << "Height: " << height << "\n";
    cout << "Pixels: " << numPixels << "\n";

    //call function to clear memory address
    stbi_image_free(image);

    vector<pixel_val> centroids;
    vector<int> assignments;

    //start algorithm runtime timer
    auto algorithmStart = chrono::steady_clock::now();

    if (bestK == 0)
    {
        vector<double> SSE_values(maxK + 1, 0.0);
        for (int k = minK; k <= maxK; k++)
        {
            SSE_values[k] = kMeans(pixels, k, centroids, assignments);
        }
        bestK = findElbow(SSE_values, minK, maxK);
    }

    cout << "Selected K " << bestK << "\n";

    double SSE = kMeans(pixels, bestK, centroids, assignments);
    cout << " SSE: " << SSE << "\n";

    //stop algorithm runtime timer
    auto algorithmEnd = chrono::steady_clock::now();

    //calculate algorithm runtime in seconds
    chrono::duration<double> algorithmRuntime = algorithmEnd - algorithmStart;

    //cout << "SSE: " << SSE << "\n";

    //reconstruct
    vector<unsigned char> outputImage(numPixels * 3);

    //
    for (int i = 0; i < numPixels; i++)
    {
        int cluster = assignments[i];
        outputImage[3*i] = static_cast<unsigned char>(round(centroids[cluster].r));
        outputImage[3*i+1] = static_cast<unsigned char>(round(centroids[cluster].g));
        outputImage[3*i+2] = static_cast<unsigned char>(round(centroids[cluster].b));
    }

    if (stbi_write_png("segmented_image.png", width, height, 3, outputImage.data(), width * 3))
    {
        cout << "Image successfully saved.\n";
    }
    else
    {
        cerr << "Failed to save image.\n";
        return 1;
    }

    //stop total runtime timer
    auto totalEnd = chrono::steady_clock::now();

    //calculate total runtime in seconds
    chrono::duration<double> totalRuntime = totalEnd - totalStart;

    //print runtime results
    cout << "Algorithm runtime: " << algorithmRuntime.count() << " seconds\n";
    cout << "Total runtime: " << totalRuntime.count() << " seconds\n";

    return 0;
};
