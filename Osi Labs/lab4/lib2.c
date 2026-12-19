#include "contract.h"
#include <math.h>

float cos_derivative(float a, float dx) {
    if (dx == 0)
        return NAN;
    double x = a;
    return (cos(x + dx) - cos(x - dx)) / (2.0 * dx);
}

static void quick_sort(int *array, size_t left, size_t right) {
    if (left >= right)
        return;

    int pivot = array[left + (right - left) / 2];
    size_t i = left, j = right;
    while (1) {
        while (array[i] < pivot)
            i++;
        while (array[j] > pivot)
            j--;
        if (i >= j)
            break;

        int temp = array[i];
        array[i] = array[j];
        array[j] = temp;
        i++;
        j--;
    }
    quick_sort(array, left, j);
    quick_sort(array, j + 1, right);
}

int *sort(int *array, size_t n) {
    if (n > 1)
        quick_sort(array, 0, n - 1);
    return array;
}
