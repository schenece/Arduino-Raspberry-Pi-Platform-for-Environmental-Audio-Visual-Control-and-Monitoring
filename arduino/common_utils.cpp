#include "common_utils.h"
#include "SpeakerController.h"
#include "LightController.h"
#include <Arduino.h>

int getRandom(int min, int max, int exclude) {
    if (min > max) {
        int temp = min;
        min = max;
        max = temp;
    }

    if (min == max) return min;

    int result;
    do {
        result = random(min, max + 1);  // inclusive upper bound
    } while (result == exclude);

    return result;
}