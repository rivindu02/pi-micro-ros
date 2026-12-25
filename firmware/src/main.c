// micro-ROS client for a Raspberry Pi: publishes host telemetry over XRCE-DDS/UDP.
#include <getopt.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <rcl/rcl.h>
#include <rclc/executor.h>
#include <rclc/rclc.h>
#include <rmw_microros/rmw_microros.h>
#include <sensor_msgs/msg/temperature.h>
#include <std_msgs/msg/float32.h>

#include "metrics.h"

#define MIN_RATE_HZ 0.1f
#define MAX_RATE_HZ 20.0f
#define PING_PERIOD_S 2
#define PING_TIMEOUT_MS 300
#define PING_ATTEMPTS 3

#define TRY(call)                                                              \
  do {                                                                         \
    rcl_ret_t rc_ = (call);                                                    \
    if (rc_ != RCL_RET_OK) {                                                   \
      fprintf(stderr, "%s:%d: %s failed (%d)\n", __FILE__, __LINE__, #call,    \
              (int)rc_);                                                       \
      return false;                                                            \
    }                                                                          \
  } while (0)

static volatile sig_atomic_t running = 1;

static struct {
  const char *agent, *port, *ns;
  float rate_hz;
} opt = {"127.0.0.1", "8888", "rvk_pi", 1.0f};

static rcl_allocator_t allocator;
static rclc_support_t support;
static rcl_node_t node;
static rcl_publisher_t pub_temperature, pub_cpu, pub_memory, pub_wifi;
static rcl_subscription_t sub_rate;
static rcl_timer_t timer;
static rclc_executor_t executor;
static std_msgs__msg__Float32 rate_msg;
static cpu_sample_t last_cpu;

static void on_signal(int sig) {
  (void)sig;
  running = 0;
}

static void publish_float(rcl_publisher_t *pub, float value) {
  std_msgs__msg__Float32 msg = {.data = value};
  // Best effort: a lost sample is replaced by the next one. The ping handles a lost agent.
  (void)!rcl_publish(pub, &msg, NULL);
}

static void on_timer(rcl_timer_t *t, int64_t last_call) {
  (void)last_call;
  if (!t) return;

  double celsius;
  if (read_cpu_temperature("", &celsius)) {
    static char frame[] = "cpu";
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    sensor_msgs__msg__Temperature msg = {0};
    msg.header.stamp.sec = (int32_t)now.tv_sec;
    msg.header.stamp.nanosec = (uint32_t)now.tv_nsec;
    msg.header.frame_id.data = frame;
    msg.header.frame_id.size = sizeof frame - 1;
    msg.header.frame_id.capacity = sizeof frame;
    msg.temperature = celsius;
    (void)!rcl_publish(&pub_temperature, &msg, NULL);
  }

  float value;
  cpu_sample_t cpu;
  if (read_cpu_sample("", &cpu)) {
    if (cpu_usage_percent(last_cpu, cpu, &value)) publish_float(&pub_cpu, value);
    last_cpu = cpu;
  }
  if (read_memory_usage("", &value)) publish_float(&pub_memory, value);
  if (read_wifi_signal("", &value)) publish_float(&pub_wifi, value);
}

static void on_rate(const void *msgin) {
  float hz = ((const std_msgs__msg__Float32 *)msgin)->data;
  if (!isfinite(hz) || hz <= 0.0f) {
    fprintf(stderr, "ignored rate %f\n", (double)hz);
    return;
  }
  hz = fminf(fmaxf(hz, MIN_RATE_HZ), MAX_RATE_HZ);
  int64_t old_period;
  if (rcl_timer_exchange_period(&timer, (int64_t)(1e9 / (double)hz), &old_period) != RCL_RET_OK) {
    fprintf(stderr, "could not change rate\n");
    return;
  }
  opt.rate_hz = hz;  // Kept across reconnects.
  printf("rate %.2f Hz\n", (double)hz);
}

static bool create_entities(rcl_init_options_t *init_options) {
  support = (rclc_support_t){0};
  node = rcl_get_zero_initialized_node();
  pub_temperature = pub_cpu = pub_memory = pub_wifi = rcl_get_zero_initialized_publisher();
  sub_rate = rcl_get_zero_initialized_subscription();
  timer = rcl_get_zero_initialized_timer();
  executor = rclc_executor_get_zero_initialized_executor();

  const rosidl_message_type_support_t *float_ts = ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Float32);
  TRY(rclc_support_init_with_options(&support, 0, NULL, init_options, &allocator));
  TRY(rclc_node_init_default(&node, "telemetry", opt.ns, &support));
  TRY(rclc_publisher_init_best_effort(&pub_temperature, &node,
      ROSIDL_GET_MSG_TYPE_SUPPORT(sensor_msgs, msg, Temperature), "cpu_temperature"));
  TRY(rclc_publisher_init_best_effort(&pub_cpu, &node, float_ts, "cpu_usage"));
  TRY(rclc_publisher_init_best_effort(&pub_memory, &node, float_ts, "memory_usage"));
  TRY(rclc_publisher_init_best_effort(&pub_wifi, &node, float_ts, "wifi_signal"));
  TRY(rclc_subscription_init_default(&sub_rate, &node, float_ts, "set_rate"));
  TRY(rclc_timer_init_default2(&timer, &support, (int64_t)(1e9 / (double)opt.rate_hz), on_timer, true));
  TRY(rclc_executor_init(&executor, &support.context, 2, &allocator));
  TRY(rclc_executor_add_timer(&executor, &timer));
  TRY(rclc_executor_add_subscription(&executor, &sub_rate, &rate_msg, on_rate, ON_NEW_DATA));
  return true;
}

// `agent_alive` false: free local state only, do not wait for replies that cannot come.
static void destroy_entities(bool agent_alive) {
  if (!agent_alive && rcl_context_is_valid(&support.context)) {
    rmw_context_t *rmw = rcl_context_get_rmw_context(&support.context);
    if (rmw) (void)rmw_uros_set_context_entity_destroy_session_timeout(rmw, 0);
  }
  (void)!rclc_executor_fini(&executor);
  (void)!rcl_timer_fini(&timer);
  (void)!rcl_subscription_fini(&sub_rate, &node);
  (void)!rcl_publisher_fini(&pub_wifi, &node);
  (void)!rcl_publisher_fini(&pub_memory, &node);
  (void)!rcl_publisher_fini(&pub_cpu, &node);
  (void)!rcl_publisher_fini(&pub_temperature, &node);
  (void)!rcl_node_fini(&node);
  (void)!rclc_support_fini(&support);
  rcl_reset_error();
}

static void spin_until_lost(void) {
  time_t next_ping = 0;
  struct timespec now;
  while (running) {
    (void)!rclc_executor_spin_some(&executor, RCL_MS_TO_NS(50));
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (now.tv_sec < next_ping) continue;
    if (rmw_uros_ping_agent(PING_TIMEOUT_MS, PING_ATTEMPTS) != RMW_RET_OK) {
      printf("agent lost\n");
      destroy_entities(false);
      return;
    }
    next_ping = now.tv_sec + PING_PERIOD_S;
  }
  destroy_entities(true);
}

// Stable key per namespace, so the agent sees a restarted client as the same one.
static uint32_t client_key(const char *s) {
  uint32_t h = 2166136261u;
  for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
  return h ? h : 1;
}

static void usage(const char *argv0) {
  fprintf(stderr, "usage: %s [-a agent_ip] [-p port] [-n namespace] [-r rate_hz]\n", argv0);
}

int main(int argc, char **argv) {
  int c;
  while ((c = getopt(argc, argv, "a:p:n:r:h")) != -1) {
    switch (c) {
      case 'a': opt.agent = optarg; break;
      case 'p': opt.port = optarg; break;
      case 'n': opt.ns = optarg; break;
      case 'r': opt.rate_hz = strtof(optarg, NULL); break;
      default: usage(argv[0]); return c == 'h' ? 0 : 2;
    }
  }
  if (!(opt.rate_hz >= MIN_RATE_HZ && opt.rate_hz <= MAX_RATE_HZ)) {
    fprintf(stderr, "rate must be %.1f to %.1f Hz\n", (double)MIN_RATE_HZ, (double)MAX_RATE_HZ);
    return 2;
  }

  setvbuf(stdout, NULL, _IOLBF, 0);
  struct sigaction sa = {.sa_handler = on_signal};
  sigaction(SIGINT, &sa, NULL);
  sigaction(SIGTERM, &sa, NULL);

  allocator = rcl_get_default_allocator();
  rcl_init_options_t init_options = rcl_get_zero_initialized_init_options();
  if (rcl_init_options_init(&init_options, allocator) != RCL_RET_OK) return 1;
  rmw_init_options_t *rmw_options = rcl_init_options_get_rmw_init_options(&init_options);
  if (rmw_uros_options_set_udp_address(opt.agent, opt.port, rmw_options) != RMW_RET_OK ||
      rmw_uros_options_set_client_key(client_key(opt.ns), rmw_options) != RMW_RET_OK) {
    fprintf(stderr, "bad agent address %s:%s\n", opt.agent, opt.port);
    return 1;
  }

  printf("waiting for agent %s:%s\n", opt.agent, opt.port);
  while (running) {
    if (rmw_uros_ping_agent_options(PING_TIMEOUT_MS, 1, rmw_options) != RMW_RET_OK) {
      nanosleep(&(struct timespec){.tv_sec = 1}, NULL);
      continue;
    }
    if (!create_entities(&init_options)) {
      destroy_entities(false);
      nanosleep(&(struct timespec){.tv_sec = 1}, NULL);
      continue;
    }
    (void)read_cpu_sample("", &last_cpu);
    printf("connected, publishing under /%s at %.2f Hz\n", opt.ns, (double)opt.rate_hz);
    spin_until_lost();
  }
  (void)!rcl_init_options_fini(&init_options);
  return 0;
}
