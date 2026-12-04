# Image Segmentation: Brute Force vs. Genetic Algorithm vs. K-means

CSC 2400 — Design of Algorithms · Undergraduate Research Project

## Project Overview

**Problem.** Image segmentation by clustering: group the pixels of an image so that pixels with similar colors end up together.

- **Input:** the N pixels of an image (each an RGB color, 0–255 per channel) and a group count K.
- **Output:** a group label for every pixel, and a segmented image. Every pixel gets exactly one label, and at most K groups are used.
- **What makes a solution better:** a lower **SSE** (sum of squared errors). For each group, find its average color, then add up the squared color distance from every pixel to its group's average. Tight, similar groups give a small SSE.
- **Goal:** *minimize* SSE.

**Why it is interesting.** The number of possible groupings grows exponentially with the number of pixels (about 581 million distinct groupings for just 20 pixels and K = 3), and minimizing SSE is NP-hard (Aloise et al., 2009). Exact search gives the best answer but only for tiny images, while heuristics scale but may give worse answers. This project compares three algorithms on the same problem to measure that trade-off.

**Example.** A 2×2 image with two dark pixels on top and two light pixels on the bottom, K = 2. The optimal grouping puts the dark pixels together and the light pixels together, with SSE = 87.5.

## Team Members


| Kelyn Brockman | Brute-force |
| Kristoffer Hawkersmith | Genetic algorithm |
| Everett Patterson| K-means |

## Repository Layout

```
Genetic_Algorithm/   Genetic algorithm (Driver.cpp, functions.hpp, Makefile)
K_Means/             K-means (main.cpp)
src/BruteForce.cpp   Brute-force algorithm
tests/               Test images (scene20.ppm / scene20.png, Vandercat.png)
results/             Output images, graphs, and raw timing data
docs/                Proposal and supporting documents
```

The Genetic_Algorithm and K_Means folders use the single-file public-domain `stb_image.h` and `stb_image_write.h` libraries (see [References](#references)). The brute-force program uses only the C++ standard library.

## Algorithms

All three algorithms solve the same problem and are scored with the same SSE.

### 1. Brute force (`src/BruteForce.cpp`)

- **What it examines:** every way to assign N pixels to at most K groups. Groupings that differ only by swapping group labels are the same grouping, so each distinct grouping is checked exactly once. The count is the sum of the Stirling numbers of the second kind, S(N,1) + … + S(N,K).
- **How it compares solutions:** it scores each grouping by SSE and keeps the lowest one seen. Running totals per group make each score cheap to compute.
- **Optimality:** guaranteed optimal, because every grouping is checked, so no unchecked grouping can score lower.
- **Complexity:** exponential, roughly O(Kᴺ) (about Kᴺ/K! distinct groupings). This is the naive exhaustive version. For a fixed K, smarter exact methods run in polynomial time with a very large exponent (Inaba et al., 1994).
- **Practical limit:** about 20 pixels. K = 3 on 20 pixels takes about 7 seconds. K = 4 on 20 pixels is estimated at about 9 minutes (estimated, not measured).

### 2. Genetic algorithm (`Genetic_Algorithm/`)

- **Representation:** a chromosome is a vector of K centroids, each an RGB color. Every pixel belongs to its nearest centroid, so every chromosome is a valid solution.
- **Initial population:** each chromosome starts with K colors picked at random from a sample of the image's pixels.
- **Fitness:** the average squared distance from each sampled pixel to its nearest centroid (negated, so higher fitness is better). It is computed on a random sample of 4000 pixels, so each generation stays fast.
- **Selection:** tournament selection. Three random chromosomes are drawn, and the best becomes a parent. The 2 best chromosomes (elite) are copied unchanged into the next generation.
- **Crossover:** for each centroid, the child takes it from parent one or parent two with equal probability.
- **Mutation:** each centroid mutates with probability 0.25. Each of its RGB values is shifted by Gaussian noise with a standard deviation of 20, and the result is kept within 0 and 255.
- **Parameters:** population 40, generations 60, elite 2, tournament size 3, mutation rate 0.25, mutation scale (standard deviation) 20, sample size 4000 pixels.
- **Stopping rule:** stops after generation 60, with no early stopping.
- **Randomness:** the random number generator is seeded with a fixed value (`mt19937 rng(0)`), so repeated runs on the same image and K give the same result.

### 3. K-means (`K_Means/`)

K-means (Lloyd, 1982) repeatedly assigns each pixel to its nearest centroid and then moves each centroid to the average color of its pixels.

- **Initialization:** K pixels are chosen at random from the image as the starting centroids. The random generator is seeded from `random_device`, so results can differ between runs.
- **Assignment step:** every pixel is assigned to its nearest centroid.
- **Update step:** each centroid moves to the average color of the pixels assigned to it. A cluster that ends up empty keeps its old centroid.
- **Stopping rule:** stops after at most 100 iterations, or earlier once the centroids have essentially stopped moving (movement below a tolerance of 0.01).
- **Choosing K:** the program can either take K from the user (manual mode) or pick K automatically with the elbow method. In automatic mode it runs K-means for K = 1 to 20, records the SSE for each, and picks the K at the elbow of the SSE curve.
- **Output:** `segmented_image.png`, with each pixel painted its centroid's color. The program prints the SSE and two runtimes: the algorithm alone and the total including loading and saving the image.
- **Guarantees:** fast, but there is no optimality guarantee, and the result depends on the starting centroids.

## Building and Running

**Requirements:** a C++17 compiler (g++ 7 or newer). No other libraries need to be installed. The stb headers are included in the folders that need them.

### Brute force

Build:

```bash
g++ -std=c++17 -O2 -o brute_force src/BruteForce.cpp
```

The arguments are the width and height the image is shrunk to, K, and an optional image file.

```bash
./brute_force 4 5 3 tests/scene20.ppm   # 4x5 image, 3 groups
./brute_force 4 5 3                     # built-in sample image
./brute_force                           # no arguments: it asks for the settings
```

On Windows, use `brute_force.exe` (or `.\brute_force.exe` in PowerShell).

It writes `result.bmp`, with the original on the left and the segmentation on the right (each group drawn in its own color).

**Input format.** The brute-force program reads PPM files (`.ppm`, P3 or P6). To convert a JPG or PNG:

- ImageMagick: `magick photo.jpg photo.ppm`
- GIMP: File > Export As > `photo.ppm`
- IrfanView: File > Save As > PPM

**Size limit.** Brute force is limited to about 20 pixels (for example 4×5). The program warns above that, since the run time grows exponentially.

### Genetic algorithm

Build and run from inside `Genetic_Algorithm/`:

```bash
cd Genetic_Algorithm
g++ -O2 -o segmenter Driver.cpp
./segmenter input.png output.png 3      # usage: segmenter input output [K]
```

On Windows, run `segmenter.exe` (or `.\segmenter.exe`) instead. If K is left out, it defaults to 3. Input is a PNG or JPG, and the output is written to the file name you give. The program prints the best centroids (R G B) it found.

### K-means

Build and run from inside `K_Means/`:

```bash
cd K_Means
g++ -std=c++11 -O2 main.cpp -o kmeans
./kmeans
```

On Windows, run `kmeans.exe` (or `.\kmeans.exe`) instead. Before building, edit line 245 of `main.cpp` to the name of your PNG file and place that PNG in the same folder as `main.cpp`. The program then asks for automatic (`a`) or manual (`m`) K selection and, in manual mode, the value of K. It writes `segmented_image.png`.

## Example Input and Output

Input `tiny.ppm` (two dark pixels on top, two light pixels below). Create it by saving this text in a file:

```
P3
2 2
255
0 0 0     10 0 0
250 250 250   255 255 255
```

```bash
./brute_force 2 2 2 tiny.ppm
```

Output (the time varies by machine):

```
Pixels:               4
Groups (K):           2
Groupings checked:    8
Best SSE (optimal):   87.5
Time (seconds):       [varies]
Group of each pixel:  0 0 1 1
Saved result.bmp (left = original, right = segmentation)
```

The dark pixels are in group 0 and the light pixels in group 1. The SSE can be checked by hand: the dark group's average is (5, 0, 0), contributing 25 + 25 = 50, and the light group's average is (252.5, 252.5, 252.5), contributing 18.75 + 18.75 = 37.5, for a total of 87.5.


## Experimental Results

All three algorithms were run on the same images and scored with the same SSE (lower is better).

- **Brute force** always finds the best possible grouping, but it only works on tiny images. The number of groupings explodes as pixels are added: about 3,000 for 9 pixels, 7 million for 16 pixels, and 581 million for 20 pixels (K = 3). Run time went from a fraction of a second to about 7 seconds over that range, and it keeps multiplying with every extra pixel.
- **Genetic algorithm and K-means** handle full-size images. K-means was faster and got lower (better) SSE than the genetic algorithm in our tests, so it was the better choice here. The genetic algorithm trades speed for flexibility, and part of its slowness comes from how our code is written.
- **Takeaway:** exact search gives the best answer but does not scale, while the heuristics scale with no guarantee of the best answer. 

raw data is in `results/`. See the presentation slides for details and limitations.


### Test machine

| Component | Specification |
|---|---|
| CPU | AMD Ryzen 5 4680U (Microsoft Surface Edition) |
| RAM | 8 GB LPDDR4x |
| GPU | Integrated AMD Radeon Vega 6 |
| Dedicated GPU memory | 512 MB |
| Operating system | Windows 11 |

## Generative AI Statement

**Brute force (Kelyn Brockman).** I wrote the brute-force clustering algorithm myself. I then used Claude (Anthropic, Sonnet 5.5) to generate an independent version to cross-check mine, comparing the number of groupings checked and the SSE on the same test images (`scene20.ppm` and a 2×2 case worked out by hand). I reviewed and tested everything I used.

**K-means.** Generative AI by OpenAI (ChatGPT) was used in the creation of this algorithm for research, guidance, and code cleanup.

The stb_image.h and stb_image_write.h libraries were not written by this team (see References). The team is responsible for the final work.

## References

- Aloise, D., Deshpande, A., Hansen, P., & Popat, P. (2009). NP-hardness of Euclidean sum-of-squares clustering. *Machine Learning, 75*(2), 245–248. https://doi.org/10.1007/s10994-009-5103-0
- Inaba, M., Katoh, N., & Imai, H. (1994). Applications of weighted Voronoi diagrams and randomization to variance-based k-clustering. *Proceedings of the ACM Symposium on Computational Geometry.* https://www.cs.princeton.edu/courses/archive/spring04/cos598B/bib/InabaKI.pdf
- Krishna, K., & Murty, M. N. (1999). Genetic K-means algorithm. *IEEE Transactions on Systems, Man, and Cybernetics, Part B, 29*(3), 433–439. https://eprints.iisc.ac.in/2937
- Graham, R. L., Knuth, D. E., & Patashnik, O. (1994). *Concrete Mathematics* (2nd ed.). Addison-Wesley.
- Levitin, A. (2012). *Introduction to the Design and Analysis of Algorithms* (3rd ed.). Pearson.
- Lloyd, S. P. (1982). Least squares quantization in PCM. *IEEE Transactions on Information Theory, 28*(2), 129–137.
- Barrett, S. stb_image.h and stb_image_write.h (public-domain single-file image libraries). https://github.com/nothings/stb
