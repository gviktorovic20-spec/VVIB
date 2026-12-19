#pragma once
#include <stddef.h>

float cos_derivative(float a, float dx);
int *sort(int *array, size_t n);

typedef float (*Derivative)(float, float);
typedef int *(*Sorter)(int *, size_t);
