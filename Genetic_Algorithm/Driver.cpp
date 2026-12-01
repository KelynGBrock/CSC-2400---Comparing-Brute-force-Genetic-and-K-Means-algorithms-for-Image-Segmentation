/*
Kristoffer Hawkersmith
Genetic Algorithim with image segmentation
11/15/26
Input: An image(PNG/JPEG) of any size
Output: An image with what looks to be lower quality due to pixels becomeing averages of pixels around them
*/

#include "functions.hpp"


int main(int argc, char* argv[])
{
    auto start = chrono::steady_clock::now();
    if ( argc < 3)
    {
        cout << "Usage: " << argv[0] << " input.(png|jpg) output.(png|jpg) {K}\n";
        return 1;
    }
    Image img;
    if (!load_image(argv[1], img))
    {
        return 1;
    }
    const int K = (argc > 3) ? stoi(argv[3]) : 3;

    const int pop_size = 40;
    const int generations = 60;
    const int elite = 2;
    const int tournament_size = 3;
    const double mutation_rate = 0.25;
    const float mutation_scale = 20.0f;
    const int sample_size = 4000;

    mt19937 rng(0);
    const size_t n_pixels = static_cast<size_t>(img.width) * img.height;

    //pick a random sample of pixels so each generation is fast
    vector<Color> sample;
    uniform_int_distribution<int> pick_pixel(0, n_pixels - 1);
    for (int i = 0; i < sample_size; i++)
    {
        size_t p =pick_pixel(rng) * 3;
        sample.push_back({float(img.data[p]), float(img.data[p+1]), float (img.data[p+2])});
    }

    // Inital population: each chromosome is k random sample colors
    uniform_int_distribution<int> pick_sample(0, sample_size - 1);
    vector<Chromosome> pop(pop_size);
    for (Chromosome& c : pop)
    {
        for (int i = 0; i < K; i++)
        {
            c.centroids.push_back(sample[pick_sample(rng)]);
        }
    }

    uniform_real_distribution<double> unit(0.0, 1.0);
    normal_distribution<float> noise(0.0f, mutation_scale);
    uniform_int_distribution<int> pick_member(0, pop_size -1);

    for (int i = 0; i < generations; i++)
    {
        //Score everyone, then sort best-first
        for ( Chromosome& c : pop) 
        {
            c.fitness = evaluate(sample, c.centroids);
        }
        sort(pop.begin(), pop.end(), [](const Chromosome& a, const Chromosome&b) { return a.fitness > b.fitness;});
        if ( i % 10 == 0)
        {
            cout << "generation " << i << "   best fitness " << pop[0].fitness << endl;
        }

        //tournament selection: pick a few at random, the best one wins
        auto tournament = [&]() -> const Chromosome&
        {
            int winner = pick_member(rng);
            for(int j = 1; j < tournament_size; j++)
            {
                int challenger = pick_member(rng);
                if (pop[challenger].fitness > pop[winner].fitness)
                {
                    winner = challenger;
                }
            }
            return pop[winner];
        };

        vector<Chromosome> next;
        for (int j = 0; j < elite; j++)
        {
            next.push_back(pop[j]);
        }

        while (static_cast<int>(next.size()) < pop_size)
        {
            const Chromosome& p1 = tournament();
            const Chromosome& p2 = tournament();
            Chromosome child;

            for (int j = 0; j < K; j++)
            {
                //Crossover: each centroid comes from one parent or the other
                Color c = (unit(rng) < 0.5) ? p1.centroids[j] : p2.centroids[j];
                // Mutation: Nudge the centroid with the random noise
                if (unit(rng) < mutation_rate)
                {
                    for (int k = 0; k < 3; k ++)
                    {
                        c[k] = clamp(c[k] + noise(rng), 0.0f, 255.0f);
                    }
                }
                child.centroids.push_back(c);
            }
            next.push_back(child);
        }
        pop = next;
    }

    //Final scoring, then pick the best chromosome
    for (Chromosome& c : pop) 
    {
        c.fitness = evaluate(sample, c.centroids);
    }
    const Chromosome& best = *max_element(pop.begin(), pop.end(), [](const Chromosome& a, const Chromosome& b) {return a.fitness < b.fitness;});

    //Paint every pixel with its nearest centroid color along with calculate SSE
    double SSE = 0.0;
    Image out = img;
    for (size_t p = 0; p < n_pixels; p++)
    {
        Color px = {float(img.data[p*3]), float(img.data[p*3 + 1]), float(img.data[p*3 + 2])};
        float d;
        const Color& c = best.centroids[nearest(px, best.centroids, d)];
        SSE += d;
        for (int i = 0; i < 3; i++)
        {
            out.data[p*3 + i] = static_cast<unsigned char>(c[i]);
        }
    }

    if (!save_image(argv[2], out))
    {
        cout << "Could not write " << argv[2] << endl;
        return 1;
    }
    cout << "Saved " << argv[2] << "\nBest centroids (R G B) :\n";
    for (const Color& c : best.centroids)
    {
        cout << "\t" << int(c[0]) << ' ' << int(c[1]) << ' ' << int(c[2]) << endl;
    }
    cout << "SSE: " << SSE << endl;
    auto end = chrono::steady_clock::now();
    chrono::duration<double> elapsed = end - start;
    cout << "Runtime: " << elapsed.count() << " seconds." << endl;
    return 0;
}
