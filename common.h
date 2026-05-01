#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>

#define ARRAY_SIZE          4000000   
#define BUCKET_COUNT        16        
#define MAX_VAL             10000     
#define THREAD_COUNT        4         
#define BUCKETS_PER_THREAD  (BUCKET_COUNT / THREAD_COUNT) 


// kubełek
typedef struct { 
    int *array; 
    int size, capacity; 
} Bucket;

static inline Bucket create_bucket(int capacity) {
    Bucket b;
    b.array = malloc(capacity * sizeof(int)); 
    b.size = 0; 
    b.capacity = capacity; 
    return b;
}

static inline void bucket_push(Bucket *b, int v) {
    if (b->size == b->capacity) { 
        b->capacity *= 2; b->array = realloc(b->array, b->capacity * sizeof(int)); 
    }
    b->array[b->size++] = v;
}

static inline void bucket_free(Bucket *b) { 
    free(b->array); 
    b->array = NULL; 
    b->size = b->capacity = 0; 
}

// pomocnicze
static inline int cmp_int(const void *a, const void *b) { return *(int*)a - *(int*)b; }

static inline int which_bucket(int v) {
    int b = (long long)v * BUCKET_COUNT / MAX_VAL;
    return b >= BUCKET_COUNT ? BUCKET_COUNT - 1 : b;
}

static inline int check_sorted(const int *a, int n) {
    for (int i = 1; i < n; i++) if (a[i] < a[i-1]) return 0;
    return 1;
}

// wypełnianie tablicy
static inline double fill(int *arr) {
    double t0 = omp_get_wtime();
    #pragma omp parallel for num_threads(THREAD_COUNT)
    for (int i = 0; i < ARRAY_SIZE; i++) {
        unsigned s = (unsigned)(omp_get_thread_num() * 1234567u + i);
        arr[i] = rand_r(&s) % MAX_VAL;
    }
    return omp_get_wtime() - t0;
}

#endif 
