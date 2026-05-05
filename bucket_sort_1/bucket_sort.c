#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>

#define ARRAY_SIZE          207360000
#define BUCKET_COUNT        248832
#define MAX_VAL             500000
#define BUCKET_SIZE         ((ARRAY_SIZE / BUCKET_COUNT) * 2 + 16)

// kubełek
typedef struct {
    int *array;
    int size, capacity;
} Bucket;

Bucket create_bucket(int capacity) {
    Bucket b;
    b.array = malloc(capacity * sizeof(int));
    b.size = 0;
    b.capacity = capacity;
    return b;
}

void bucket_push(Bucket *b, int v) {
    b->array[b->size++] = v;
}

void bucket_free(Bucket *b) {
    free(b->array);
    b->array = NULL;
    b->size = b->capacity = 0;
}

// pomocnicze
int cmp_int(const void *a, const void *b) { return *(int*)a - *(int*)b; }

// funkcja sprawdza do ktorego kubełka powinna trafić liczba
int which_bucket(int v, int range_start, int range_end, int buckets_per_thread) {
    if (v < range_start || v >= range_end) return -1;

    int local_offset = v - range_start;
    int range_len = range_end - range_start;

    int bn = (int)((double)local_offset * buckets_per_thread / range_len);

    if (bn >= buckets_per_thread) bn = buckets_per_thread - 1;

    return bn;
}

int check_sorted(const int *a, int n) {
    for (int i = 1; i < n; i++) if (a[i] < a[i-1]) return 0;
    return 1;
}

// wypełnianie tablicy
double fill(int *arr) {
    double time = omp_get_wtime();
    #pragma omp parallel for
    for (int i = 0; i < ARRAY_SIZE; i++) {
        unsigned seed = (unsigned)(omp_get_thread_num() * 1234567u + i);
        arr[i] = rand_r(&seed) % MAX_VAL;
    }
    return omp_get_wtime() - time;
}

FILE* get_file(char* name){
    FILE* fptr = fopen(name, "a");
    long size = ftell(fptr);
    if (size == -1L){
        return NULL;
    } else if(size == 0L){
        fprintf(fptr,"threads,fill[s],scatter[s],sort[s],gather[s],total[s],sorted\n");
    }
    return fptr;
}

// ── SORTOWANIE ──────────────────────────────────────────────────────────
typedef struct {
    double scatter_s;
    double sort_s;
    double gather_s;
    double total_s;
    int    sorted;
} SortResult;

SortResult bucket_sort(int *arr, int *out, int num_threads) {
    const int BUCKETS_PER_THREAD = BUCKET_COUNT / num_threads;
    const int RANGE_PER_THREAD   = MAX_VAL / num_threads;

    // Alokacja WSZYSTKICH kubełków
    Bucket* buckets = malloc(sizeof(Bucket) * BUCKET_COUNT);
    for (int i = 0; i < BUCKET_COUNT; i++) {
        buckets[i] = create_bucket(BUCKET_SIZE);
    }

    double start_time = omp_get_wtime();
    double scatter_end, sort_end, gather_end;

    #pragma omp parallel num_threads(num_threads) shared(arr, buckets, scatter_end, sort_end, gather_end)
    {
        int tid           = omp_get_thread_num();
        int bucket_offset = tid * BUCKETS_PER_THREAD;

        int thread_range_start = tid * RANGE_PER_THREAD;
        int thread_range_end   = (tid == num_threads - 1) ? MAX_VAL : (tid + 1) * RANGE_PER_THREAD;

        // SCATTER
        for (int i = 0; i < ARRAY_SIZE; i++) {
            int bn = which_bucket(arr[i], thread_range_start, thread_range_end, BUCKETS_PER_THREAD);
            if (bn >= 0) {
                bucket_push(&buckets[bucket_offset + bn], arr[i]);
            }
        }
        // ... reszta kodu bez zmian ...

        #pragma omp barrier
        #pragma omp single
        { scatter_end = omp_get_wtime(); }

        // SORT – każdy wątek sortuje własne kubełki
        for (int lb = 0; lb < BUCKETS_PER_THREAD; lb++) {
            Bucket *b = &buckets[bucket_offset + lb];
            qsort(b->array, b->size, sizeof(int), cmp_int);
        }

        #pragma omp barrier
        #pragma omp single
        { sort_end = omp_get_wtime(); }

        // GATHER – każdy wątek zapisuje do swojego fragmentu tablicy wyjściowej
        // Obliczamy offset w out[] jako sumę rozmiarów kubełków wątków o niższym id
        int write_offset = 0;
        for (int t = 0; t < tid; t++) {
            int other_offset = t * BUCKETS_PER_THREAD;
            for (int lb = 0; lb < BUCKETS_PER_THREAD; lb++) {
                write_offset += buckets[other_offset + lb].size;
            }
        }

        for (int lb = 0; lb < BUCKETS_PER_THREAD; lb++) {
            Bucket *b = &buckets[bucket_offset + lb];
            memcpy(out + write_offset, b->array, b->size * sizeof(int));
            write_offset += b->size;
        }

        #pragma omp barrier
        #pragma omp single
        { gather_end = omp_get_wtime(); }
    }

    for (int i = 0; i < BUCKET_COUNT; i++) bucket_free(&buckets[i]);
    free(buckets);

    SortResult res;
    res.scatter_s = scatter_end  - start_time;
    res.sort_s    = sort_end     - scatter_end;
    res.gather_s  = gather_end   - sort_end;
    res.total_s   = gather_end   - start_time;
    res.sorted    = check_sorted(out, ARRAY_SIZE);
    return res;
}
// ─────────────────────────────────────────────────────────────────────────────


int main(int argc, char* argv[]) {
    int num_threads = 0;
    if ( argc == 1){
        printf("No argument given defaulting to 4 threads\n");
        num_threads = 4;
    }

    if (argc >= 2){
        char* endptr;
        num_threads = (int) strtol(argv[1], &endptr, 10);
        if (endptr == argv[1]) {
            printf("No digits were found.\n");
        } else if (*endptr != '\0') {
            printf("Invalid character: %c\n", *endptr);
        } else {
            printf("Number of threads declared: %d\n", num_threads);
        }
    }
    if (num_threads == 0){
        fputs("Declared 0 threads, aborting program\n", stderr); return 1;
    }

    FILE* file = get_file("sorting_1.csv");
    if (!file){
        fputs("Failed to find and/or create a file, aborting program\n", stderr); return 1;
    }
    omp_set_num_threads(num_threads);


    int *arr = malloc(ARRAY_SIZE * sizeof(int));
    int *out = malloc(ARRAY_SIZE * sizeof(int));
    if (!arr || !out) { fputs("Failed to initialize arrays, aborting program\n", stderr); return 1; }

    printf("ARRAY_SIZE=%d  BUCKET_COUNT=%d  THREAD_COUNT=%d  BUCKETS_PER_THREAD=%d  MAX_VAL=%d  BUCKET_SIZE=%d\n\n",
           ARRAY_SIZE, BUCKET_COUNT, num_threads, BUCKET_COUNT / num_threads, MAX_VAL, BUCKET_SIZE);


    double fill_time = fill(arr);

    SortResult res = bucket_sort(arr, out, num_threads);

    fprintf(file, "%d,%.4f,%.4f,%.4f,%.4f,%.4f,%s\n",
         num_threads, fill_time, res.scatter_s, res.sort_s, res.gather_s, res.total_s, res.sorted ? "YES" : "NO");

    free(arr); free(out);
    return 0;
}