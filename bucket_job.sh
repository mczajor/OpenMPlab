#!/bin/bash

#SBATCH -J bucket_sort_job
#SBATCH -N 1
#SBATCH --ntasks=48
#SBATCH -t 00:15:00
#SBATCH -A plgmpr26-cpu
#SBATCH -p plgrid
#SBATCH -o bucket.out


for i in {1..10}
do
    for count in 1 3 6 12 24 48
    do
        echo $i $count
    done
done