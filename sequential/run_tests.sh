#!/bin/bash

#SBATCH -J bucket_sort_sequential
#SBATCH -N 1
#SBATCH --ntasks=1
#SBATCH -t 01:00:00
#SBATCH -A plgmpr26-cpu
#SBATCH -p plgrid
#SBATCH -o out_seq.txt

# Kompilacja
gcc -O3 bucket_sort.c -o bucket_sort

# Parametry eksperymentu
ITERACJE=5
MAX_ARRAY=207360000
CSV_FILE="sorting.csv"

# Tablice parametrów do przetestowania
SIZES=(20736000 41472000 103680000 155520000 $MAX_ARRAY)

# 2. Różne ilości kubełków (szukamy optymalnej)
BUCKETS=(1000 10000 100000 248832)

echo "Rozpoczynam eksperyment..."

for size in "${SIZES[@]}"; do
    for count in "${BUCKETS[@]}"; do
        # Obliczamy bezpieczny rozmiar kubełka
        b_size=$(( (size / count) * 2 + 100 ))

        echo "Test: Size=$size, Buckets=$count, Reps=$ITERACJE"

        for i in $(seq 1 $ITERACJE); do
            ./bucket_sort "$size" "$count" "$b_size"
        done
    done
done

echo "Eksperyment zakończony. Wyniki w $CSV_FILE"