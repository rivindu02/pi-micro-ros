#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "metrics.h"

#define CHECK(x) \
  do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)
#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-3)

static char root[] = "metricsXXXXXX";

static void put(const char *path, const char *text) {
  char full[256];
  snprintf(full, sizeof full, "%s%s", root, path);
  for (char *p = full + sizeof root; *p; p++)
    if (*p == '/') { *p = 0; mkdir(full, 0755); *p = '/'; }
  FILE *f = fopen(full, "w");
  CHECK(f);
  fputs(text, f);
  fclose(f);
}

int main(void) {
  CHECK(mkdtemp(root));
  double t;
  float v;
  cpu_sample_t a, b;

  // Missing files report "unavailable".
  CHECK(!read_cpu_temperature(root, &t));
  CHECK(!read_cpu_sample(root, &a));
  CHECK(!read_memory_usage(root, &v));
  CHECK(!read_wifi_signal(root, &v));

  put("/sys/class/thermal/thermal_zone0/temp", "48686\n");
  CHECK(read_cpu_temperature(root, &t) && NEAR(t, 48.686));

  put("/proc/stat", "cpu  100 0 50 800 50 0 0 0 0 0\ncpu0 1 1 1 1 1 1 1 1 0 0\n");
  CHECK(read_cpu_sample(root, &a) && a.total == 1000 && a.busy == 150);
  put("/proc/stat", "cpu  120 0 55 870 55 0 0 0 0 0\n");
  CHECK(read_cpu_sample(root, &b));
  CHECK(cpu_usage_percent(a, b, &v) && NEAR(v, 25.0));
  CHECK(!cpu_usage_percent(a, a, &v));
  CHECK(!cpu_usage_percent(b, a, &v));

  put("/proc/meminfo", "MemTotal:  4000 kB\nMemFree:  100 kB\nMemAvailable:  3000 kB\n");
  CHECK(read_memory_usage(root, &v) && NEAR(v, 25.0));
  put("/proc/meminfo", "MemTotal:  4000 kB\n");
  CHECK(!read_memory_usage(root, &v));

  const char *head = "Inter-| sta-|   Quality        |\n face | tus | link level noise |\n";
  put("/proc/net/wireless", head);
  CHECK(!read_wifi_signal(root, &v));
  char wifi[256];
  snprintf(wifi, sizeof wifi, "%s wlan0: 0000   70.  -39.  -256        0      0\n", head);
  put("/proc/net/wireless", wifi);
  CHECK(read_wifi_signal(root, &v) && NEAR(v, -39.0));

  puts("metrics: ok");
  return 0;
}
