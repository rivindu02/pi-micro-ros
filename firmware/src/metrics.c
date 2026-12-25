#include "metrics.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static FILE *open_under(const char *root, const char *path) {
  char full[512];
  int n = snprintf(full, sizeof full, "%s%s", root, path);
  if (n < 0 || (size_t)n >= sizeof full) return NULL;
  return fopen(full, "r");
}

bool read_cpu_temperature(const char *root, double *celsius) {
  FILE *f = open_under(root, "/sys/class/thermal/thermal_zone0/temp");
  if (!f) return false;
  long millidegrees;
  bool ok = fscanf(f, "%ld", &millidegrees) == 1;
  fclose(f);
  if (ok) *celsius = millidegrees / 1000.0;
  return ok;
}

bool read_cpu_sample(const char *root, cpu_sample_t *sample) {
  FILE *f = open_under(root, "/proc/stat");
  if (!f) return false;
  // user nice system idle iowait irq softirq steal. Guest time is already in user.
  uint64_t v[8] = {0};
  int n = fscanf(f,
                 "cpu %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64
                 " %" SCNu64 " %" SCNu64 " %" SCNu64,
                 &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]);
  fclose(f);
  if (n != 8) return false;
  sample->total = 0;
  for (int i = 0; i < 8; i++) sample->total += v[i];
  sample->busy = sample->total - v[3] - v[4];
  return true;
}

bool cpu_usage_percent(cpu_sample_t before, cpu_sample_t after, float *percent) {
  // iowait may go backwards, so busy and total are both checked.
  if (after.total <= before.total || after.busy < before.busy) return false;
  double p = 100.0 * (double)(after.busy - before.busy) / (double)(after.total - before.total);
  *percent = (float)(p > 100.0 ? 100.0 : p);
  return true;
}

bool read_memory_usage(const char *root, float *percent) {
  FILE *f = open_under(root, "/proc/meminfo");
  if (!f) return false;
  char line[128];
  uint64_t total = 0, available = 0;
  bool have_available = false;
  while (fgets(line, sizeof line, f)) {
    sscanf(line, "MemTotal: %" SCNu64, &total);
    if (sscanf(line, "MemAvailable: %" SCNu64, &available) == 1) have_available = true;
  }
  fclose(f);
  if (!have_available || total == 0 || available > total) return false;
  *percent = (float)(100.0 * (double)(total - available) / (double)total);
  return true;
}

bool read_wifi_signal(const char *root, float *dbm) {
  FILE *f = open_under(root, "/proc/net/wireless");
  if (!f) return false;
  char line[256];
  bool ok = false;
  // Two header lines, then "wlan0: 0000   70.  -39.  -256 ..."
  for (int i = 0; !ok && fgets(line, sizeof line, f); i++) {
    if (i < 2) continue;
    char *colon = strchr(line, ':');
    float link, level;
    if (colon && sscanf(colon + 1, " %*x %f %f", &link, &level) == 2) {
      *dbm = level;
      ok = true;
    }
  }
  fclose(f);
  return ok;
}
