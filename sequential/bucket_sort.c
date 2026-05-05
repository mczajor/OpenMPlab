#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
int which_bucket(int v, int bucket_count) {
    double bucket_range = (double)MAX_VAL / bucket_count;
    return v / bucket_range;
}

int check_sorted(const int *a, int n) {
    for (int i = 1; i < n; i++) if (a[i] < a[i-1]) return 0;
    return 1;
}

// wypełnianie tablicy
double fill(int *arr, int array_size) {
    clock_t start = clock();
    for (int i = 0; i < array_size; i++) {
        arr[i] = rand() % MAX_VAL;
    }
    return (double)(clock() - start) / CLOCKS_PER_SEC;
}

FILE* get_file(char* name){
    FILE* fptr = fopen(name, "a");
    fseek(fptr, 0, SEEK_END);
    long size = ftell(fptr);
    if (size == 0L){
        fprintf(fptr,"array_size,bucket_count,bucket_size,fill[s],scatter[s],sort[s],gather[s],total[s],sorted\n");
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

SortResult bucket_sort(int *arr, int *out, int array_size, int bucket_count, int bucket_size) {

    // Alokacja kubełków
    Bucket* buckets = malloc(sizeof(Bucket) * bucket_count);
    for (int i = 0; i < bucket_count; i++) {
        buckets[i] = create_bucket(bucket_size);
    }

    clock_t start_time = clock();
    clock_t scatter_end, sort_end, gather_end;

    // SCATTER – każdy wątek czyta całą tablicę, zapisuje do swoich kubełków
    for (int i = 0; i < array_size; i++) {
        int bn = which_bucket(arr[i], bucket_count);
        if (bn >= 0) {
            bucket_push(&buckets[bn], arr[i]);
        }
    }

    scatter_end = clock();

    // SORT – sortujemy kubełki
    for (int lb = 0; lb < bucket_count; lb++) {
        Bucket *b = &buckets[lb];
        qsort(b->array, b->size, sizeof(int), cmp_int);
    }

    sort_end = clock();

    // GATHER – zapisujemy wartości kubełków po kolei do tablicy wyjściowej
    int write_offset = 0;

    for (int lb = 0; lb < bucket_count; lb++) {
        Bucket *b = &buckets[lb];

        if (b->size > 0) {
            memcpy(out + write_offset, b->array, b->size * sizeof(int));
            write_offset += b->size;
        }
    }

    gather_end = clock();

    for (int i = 0; i < bucket_count; i++) bucket_free(&buckets[i]);
    free(buckets);

    SortResult res;
    res.scatter_s = (double)(scatter_end  - start_time) / CLOCKS_PER_SEC;
    res.sort_s    = (double)(sort_end     - scatter_end) / CLOCKS_PER_SEC;
    res.gather_s  = (double)(gather_end   - sort_end)    / CLOCKS_PER_SEC;
    res.total_s   = (double)(gather_end   - start_time)  / CLOCKS_PER_SEC;
    res.sorted    = check_sorted(out, array_size);
    return res;
}
// ─────────────────────────────────────────────────────────────────────────────


int main(int argc, char* argv[]) {

    int array_size = ARRAY_SIZE;
    int bucket_count = BUCKET_COUNT;
    int bucket_size = BUCKET_SIZE;

    if (argc > 1) {
        array_size = atoi(argv[1]);
    }
    if (argc > 2) {
        bucket_count = atoi(argv[2]);
    }
    if (argc > 3) {
        bucket_size = atoi(argv[3]);
    }

    FILE* file = get_file("sorting.csv");
    if (!file){
        fputs("Failed to find and/or create a file, aborting program\n", stderr); return 1;
    }

    int *arr = malloc(array_size * sizeof(int));
    int *out = malloc(array_size * sizeof(int));
    if (!arr || !out) { fputs("Failed to initialize arrays, aborting program\n", stderr); return 1; }

    srand((unsigned int)time(NULL));

    printf("ARRAY_SIZE=%d  BUCKET_COUNT=%d  MAX_VAL=%d  BUCKET_SIZE=%d\n\n",
           array_size, bucket_count, MAX_VAL, bucket_size);


    double fill_time = fill(arr, array_size);

    SortResult res = bucket_sort(arr, out, array_size, bucket_count, bucket_size);

    fprintf(file, "%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%s\n",
     array_size, bucket_count, bucket_size, fill_time,
     res.scatter_s, res.sort_s, res.gather_s, res.total_s, res.sorted ? "YES" : "NO");

    free(arr); free(out);
    return 0;
}