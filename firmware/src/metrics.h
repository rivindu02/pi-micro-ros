// Host metrics read from /proc and /sys.
// `root` is a path prefix: "" on the Pi, a fixture folder in tests.
// Each reader returns false when the value is unavailable.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
  uint64_t busy;
  uint64_t total;
} cpu_sample_t;

bool read_cpu_temperature(const char *root, double *celsius);
bool read_cpu_sample(const char *root, cpu_sample_t *sample);
bool cpu_usage_percent(cpu_sample_t before, cpu_sample_t after, float *percent);
bool read_memory_usage(const char *root, float *percent);
bool read_wifi_signal(const char *root, float *dbm);
