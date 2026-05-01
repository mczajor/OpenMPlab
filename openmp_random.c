#include <stdio.h>
#include <stdlib.h>
#include <omp.h>


#define REPEATS 5
#define UNIFORM_SAMPLES 1000000L


static const long SIZES[]  = {100000L, 500000L, 1000000L, 5000000L, 10000000L, 50000000L};
static const int  NUM_SIZES = 6;

typedef struct { omp_sched_t type; int chunk; const char *name; } Schedule;
static const Schedule SCHEDULES[] = {
    { omp_sched_static,  0,    "static_default" },
    { omp_sched_static,  100,  "static_100"     },
    { omp_sched_static,  1000, "static_1000"    },
    { omp_sched_static,  10000,"static_10000"   },
    { omp_sched_dynamic, 1,    "dynamic_1"      },
    { omp_sched_dynamic, 100,  "dynamic_100"    },
    { omp_sched_dynamic, 1000, "dynamic_1000"   },
    { omp_sched_guided,  1,    "guided_1"       },
    { omp_sched_guided,  100,  "guided_100"     },
    { omp_sched_auto,    0,    "auto"           },
};
static const int NUM_SCHEDULES = 10;

int main(void) {
    int nthreads = omp_get_max_threads();
    printf("Liczba wątków: %d\n", nthreads);

    long max_n = SIZES[NUM_SIZES - 1];
    int *arr = malloc(max_n * sizeof(int));
    if (!arr) { perror("malloc"); return 1; }

 
    FILE *ft = fopen("times.csv", "w");
    fprintf(ft, "schedule,chunk,array_size,repeat,time_s\n");

    for(int current = 0; current < NUM_SIZES; current++) {
        long size = SIZES[current];
        printf("Rozmiar %ld... \n", size);
        for(int repeat =0; repeat<REPEATS; repeat++){
            volatile int *varr = arr;          // blokuje optymalizacje zapisu
            double start_time = omp_get_wtime();
            for(long i=0; i<size; i++){
                unsigned int seed = (unsigned int) (repeat * 1234567u + i);
                varr[i] = rand_r(&seed);
            }
            double time_taken = omp_get_wtime() - start_time;
            fprintf(ft, "NO_THREADS,0,%ld,%d,%.6f\n", size, repeat + 1, time_taken);
        }
    }


    for (int current = 0; current < NUM_SIZES; current++) {
        long size = SIZES[current];
        printf("Rozmiar %ld...\n", size);

        for (int sj = 0; sj < NUM_SCHEDULES; sj++) {
            omp_set_schedule(SCHEDULES[sj].type, SCHEDULES[sj].chunk);

            for (int repeat = 0; repeat < REPEATS; repeat++) {
                double start_time = omp_get_wtime();
                volatile int *varr = arr;

                #pragma omp parallel for schedule(runtime)
                for (long i = 0; i < size; i++) {
                    unsigned int seed = (unsigned int)(omp_get_thread_num() * 1234567u + i);
                    varr[i] = rand_r(&seed);
                }

                double time_taken = omp_get_wtime() - start_time;
                fprintf(ft, "%s,%d,%ld,%d,%.6f\n",
                        SCHEDULES[sj].name, SCHEDULES[sj].chunk, size, repeat + 1, time_taken);
            }
        }
    }
    fclose(ft);
    printf("Zapisano: times.csv\n");



    FILE *fu = fopen("uniform_samples.csv", "w");
    fprintf(fu, "value\n");

    omp_set_schedule(omp_sched_static, 0);

    int *samples = malloc(UNIFORM_SAMPLES * sizeof(int));
    if (!samples) { perror("malloc samples"); return 1; }

    #pragma omp parallel for schedule(runtime)
    for (long i = 0; i < UNIFORM_SAMPLES; i++) {
        unsigned int seed = (unsigned int)(omp_get_thread_num() * 1234567u + i);
        samples[i] = rand_r(&seed);
    }

    for (long i = 0; i < UNIFORM_SAMPLES; i++) {
        fprintf(fu, "%d\n", samples[i]);
    }

    free(samples);
    fclose(fu);
    printf("Zapisano: uniform_samples.csv\n");

    free(arr);
    return 0;
}