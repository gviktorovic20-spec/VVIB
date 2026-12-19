#include "contract.h"
#include <math.h>

float cos_derivative(float a, float dx) {
    if (dx == 0)
        return NAN;
    double x = a;
    return (cos(x + dx) - cos(x)) / dx;
}

int *sort(int *array, size_t n) {
    for (size_t i = n; i > 1; i--) {
        for (size_t j = 0; j + 1 < i; j++) {
            if (array[j] > array[j + 1]) {
                int temp = array[j];
                array[j] = array[j + 1];
                array[j + 1] = temp;
            }
        }
    }
    return array;
}
