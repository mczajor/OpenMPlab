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

void bucket_push_with_bucket(Bucket *b_receive, Bucket *b_give) {
    for (int i = 0; i < b_give->size; i++) {
        bucket_push(b_receive, b_give->array[i]);
    }
}

void bucket_free(Bucket *b) {
    free(b->array);
    b->array = NULL;
    b->size = b->capacity = 0;
}

// pomocnicze
int cmp_int(const void *a, const void *b) { return *(int*)a - *(int*)b; }


// funkcja sprawdza do ktorego kubełka powinna trafić liczba
int which_bucket(int v) {
    int bucket_number = (long long)v * BUCKET_COUNT / MAX_VAL;
    return bucket_number >= BUCKET_COUNT ? BUCKET_COUNT - 1 : bucket_number;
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
        fprintf(fptr,"threads,fill[s],scatter[s],merge[s],sort[s],gather[s],total[s],sorted\n");
    }
    return fptr;
}

// ── SORTOWANIE ──────────────────────────────────────────────────────────
typedef struct {
    double scatter_s;
    double merge_s;
    double sort_s;
    double gather_s;
    double total_s;
    int    sorted;
} SortResult;

SortResult bucket_sort(int *arr, int *out, int num_threads) {
    const int BUCKETS_PER_THREAD = BUCKET_COUNT / num_threads;
    const int chunk = ARRAY_SIZE / num_threads;

    // Alokacja mini_buckets na stercie
    Bucket **mini_buckets = malloc(num_threads * sizeof(Bucket*));
    for (int t = 0; t < num_threads; t++) {
        mini_buckets[t] = malloc(BUCKET_COUNT * sizeof(Bucket));
        for (int i = 0; i < BUCKET_COUNT; i++) {
            mini_buckets[t][i] = create_bucket(BUCKET_SIZE / num_threads + 16);
        }
    }

    // Alokacja kubełków globalnych
    Bucket *buckets = malloc(BUCKET_COUNT * sizeof(Bucket));
    for (int i = 0; i < BUCKET_COUNT; i++) {
        buckets[i] = create_bucket(BUCKET_SIZE);
    }

    double start_time = omp_get_wtime();
    double scatter_time, merge_time, sort_time, gather_time;

    // SCATTER
    #pragma omp parallel num_threads(num_threads)
    {
        int tid = omp_get_thread_num();
        int start_index = tid * chunk;
        int end_index = (tid == num_threads - 1) ? ARRAY_SIZE : start_index + chunk;
        for (int i = start_index; i < end_index; i++) {
            int b = which_bucket(arr[i]);
            bucket_push(&mini_buckets[tid][b], arr[i]);
        }
    }

    scatter_time = omp_get_wtime();

    // ŁĄCZENIE
    #pragma omp parallel num_threads(num_threads)
    {
        int tid = omp_get_thread_num();
        int start_b = tid * BUCKETS_PER_THREAD;
        int end_b   = start_b + BUCKETS_PER_THREAD;
        for (int i = start_b; i < end_b; i++) {
            for (int t = 0; t < num_threads; t++) {
                bucket_push_with_bucket(&buckets[i], &mini_buckets[t][i]);
            }
        }
    }

    merge_time = omp_get_wtime();

    // SORT
    #pragma omp parallel num_threads(num_threads)
    {
        int tid = omp_get_thread_num();
        int start_b = tid * BUCKETS_PER_THREAD;
        for (int lb = 0; lb < BUCKETS_PER_THREAD; lb++) {
            Bucket *b = &buckets[start_b + lb];
            qsort(b->array, b->size, sizeof(int), cmp_int);
        }
    }
    sort_time = omp_get_wtime();

    // GATHER – obliczenie offsetów sekwencyjnie
    int *offset = malloc(BUCKET_COUNT * sizeof(int));
    offset[0] = 0;
    for (int b = 1; b < BUCKET_COUNT; b++)
        offset[b] = offset[b-1] + buckets[b-1].size;

    #pragma omp parallel num_threads(num_threads)
    {
        int tid = omp_get_thread_num();
        int start_b = tid * BUCKETS_PER_THREAD;
        for (int lb = 0; lb < BUCKETS_PER_THREAD; lb++) {
            int b = start_b + lb;
            memcpy(out + offset[b], buckets[b].array, buckets[b].size * sizeof(int));
        }
    }
    gather_time = omp_get_wtime();

    // Zwolnienie pamięci
    for (int t = 0; t < num_threads; t++) {
        for (int i = 0; i < BUCKET_COUNT; i++) bucket_free(&mini_buckets[t][i]);
        free(mini_buckets[t]);
    }
    free(mini_buckets);
    for (int i = 0; i < BUCKET_COUNT; i++) bucket_free(&buckets[i]);
    free(buckets);
    free(offset);

    SortResult res;
    res.scatter_s = scatter_time - start_time;
    res.merge_s   = merge_time   - scatter_time;
    res.sort_s    = sort_time    - merge_time;
    res.gather_s  = gather_time  - sort_time;
    res.total_s   = gather_time  - start_time;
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

    FILE* file = get_file("sorting_3.csv");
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

    fprintf(file, "%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%s\n",
         num_threads, fill_time, res.scatter_s, res.merge_s, res.sort_s, res.gather_s, res.total_s, res.sorted ? "YES" : "NO");

    free(arr); free(out);
    return 0;
}