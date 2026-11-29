#include "edge_model.h"
#include <math.h>

/* Frozen models/smartguard_tree.json, format 1, SHA-256
 * 9f1abb6a838f40d8c482ae50a29f6a8b971aafffaf9f5ffbe5c2b6affd35d7f4.
 * Reference: double feature arithmetic, cast to float32, compare to doubles. */
void edge_window_reset(edge_window_t *window) { if (window) window->count = 0; }
int edge_window_push(edge_window_t *window, int valid, int16_t ax, int16_t az) {
    if (!window) return -1;
    if (!valid || window->count >= EDGE_WINDOW_SAMPLES || ax <= -3920 || ax >= 3920 || az <= -3920 || az >= 3920) {
        edge_window_reset(window); return -1;
    }
    window->ax[window->count] = ax; window->az[window->count] = az;
    return ++window->count == EDGE_WINDOW_SAMPLES ? 1 : 0;
}
int edge_features(const int16_t *ax, const int16_t *az, size_t n, float *range, float *stddev) {
    if (!ax || !az || !range || !stddev || n != EDGE_WINDOW_SAMPLES) return 0;
    double sum = 0.0, min_z = 0.0, max_z = 0.0;
    for (size_t i = 0; i < n; ++i) {
        if (ax[i] <= -3920 || ax[i] >= 3920 || az[i] <= -3920 || az[i] >= 3920) return 0;
        double z = (double)az[i] / 1000.0;
        if (i == 0 || z < min_z) min_z = z;
        if (i == 0 || z > max_z) max_z = z;
        sum += (double)ax[i] / 1000.0;
    }
    double mean = sum / (double)n, variance = 0.0;
    for (size_t i = 0; i < n; ++i) {
        double delta = (double)ax[i] / 1000.0 - mean;
        variance += delta * delta;
    }
    *range = (float)(max_z - min_z);
    *stddev = (float)sqrt(variance / (double)n);
    return 1;
}
edge_class_t edge_predict(float range, float stddev) {
    if (!isfinite(range) || !isfinite(stddev) || range < 0.0f || stddev < 0.0f) return EDGE_INVALID;
    if ((double)range <= 0.02049999963492155) return EDGE_STATIONARY;
    if ((double)stddev <= 0.024368715938180685) return EDGE_MINOR;
    return EDGE_SIGNIFICANT;
}
