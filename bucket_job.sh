#!/bin/bash

#SBATCH -J bucket_sort_experiment
#SBATCH -N 1
#SBATCH --ntasks=48
#SBATCH -t 01:00:00
#SBATCH -A plgmpr26-cpu
#SBATCH -p plgrid
#SBATCH -o experiment.out

if [ -z "$1" ]; then
    echo "ERROR: you should give the directory name as the argument"
    exit 1
fi

DIR=$1
SOURCE="$DIR/bucket_sort.c"
BINARY="$DIR/bucket_sort"

gcc -O3 "$SOURCE" -o "$BINARY" -fopenmp

if [ $? -ne 0 ]; then
    echo "Compilation error!"
    exit 1
fi

echo "Beginning the tests for dir: $DIR"

for i in {1..10}
do
    echo "--- Repetition $i/10 ---"
    for threads in 1 3 6 12 24 48
    do

        # Ustawienie zmiennej środowiskowej dla OpenMP
        export OMP_NUM_THREADS=$threads

        # Uruchomienie programu
        $BINARY "$threads"
    done
done

echo "Eksperyment zakończony."