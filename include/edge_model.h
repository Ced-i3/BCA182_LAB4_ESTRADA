#ifndef SMARTGUARD_EDGE_MODEL_H
#define SMARTGUARD_EDGE_MODEL_H
#include <stdint.h>
#include <stddef.h>
#define EDGE_WINDOW_SAMPLES 100U
typedef enum { EDGE_STATIONARY = 0, EDGE_MINOR = 1, EDGE_SIGNIFICANT = 2, EDGE_INVALID = 255 } edge_class_t;
typedef struct { int16_t ax[EDGE_WINDOW_SAMPLES], az[EDGE_WINDOW_SAMPLES]; uint16_t count; } edge_window_t;
void edge_window_reset(edge_window_t *window);
/* -1: invalid/reset, 0: incomplete, 1: exactly 100 samples. */
int edge_window_push(edge_window_t *window, int valid, int16_t ax_mg, int16_t az_mg);
/* Inputs are the same truncated millig values transmitted by collection firmware. */
int edge_features(const int16_t *ax_mg, const int16_t *az_mg, size_t count, float *az_range, float *ax_std);
edge_class_t edge_predict(float az_range, float ax_std);
#endif
