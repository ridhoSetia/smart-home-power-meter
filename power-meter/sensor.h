#ifndef SENSOR_H
#define SENSOR_H

#include "config.h"

void calculateACMetricsPresisi() {
  unsigned long start_time = millis();
  int n_samples = 0;
  long sum_raw_v = 0, sum_raw_i = 0;

  while ((millis() - start_time) < SAMPLING_PERIOD_MS && n_samples < MAX_SAMPLES) {
    int v_accum = 0;
    for (int k = 0; k < 4; k++) {
      v_accum += analogRead(PIN_VOLTAGE);
      delayMicroseconds(4);
    }
    int v_val = v_accum >> 2;

    int i_accum = 0;
    for (int k = 0; k < 16; k++) {
      i_accum += analogRead(PIN_CURRENT);
      delayMicroseconds(2);
    }
    int i_val = i_accum >> 4;

    raw_v_arr[n_samples] = v_val;
    raw_i_arr[n_samples] = i_val;
    sum_raw_v += v_val;
    sum_raw_i += i_val;
    n_samples++;

    delayMicroseconds(180);
  }

  if (n_samples < 100) {
    v_rms = 0.0f;
    i_rms = 0.0f;
    p_active = 0.0f;
    p_apparent = 0.0f;
    power_factor = 0.0f;
    return;
  }

  float v_offset_approx = (float)sum_raw_v / n_samples;

  const float HYST_THRESHOLD = 40.0f;
  bool armed = false;
  int zc_indices[25];
  int zc_count = 0;

  for (int n = 0; n < n_samples; n++) {
    float v_diff = (float)raw_v_arr[n] - v_offset_approx;
    if (v_diff < -HYST_THRESHOLD) {
      armed = true;
    }
    if (armed && v_diff >= 0.0f) {
      if (zc_count == 0 || (n - zc_indices[zc_count - 1] >= 35)) {
        if (zc_count < 25) {
          zc_indices[zc_count++] = n;
        }
      }
      armed = false;
    }
  }

  if (zc_count < 3) {
    v_rms = 0.0f;
    i_rms = 0.0f;
    p_active = 0.0f;
    p_apparent = 0.0f;
    power_factor = 0.0f;
    return;
  }

  int start_idx = zc_indices[0];
  int end_idx = zc_indices[zc_count - 1];
  int cycle_samples = end_idx - start_idx;

  if (cycle_samples < 70) {
    v_rms = 0.0f;
    i_rms = 0.0f;
    p_active = 0.0f;
    p_apparent = 0.0f;
    power_factor = 0.0f;
    return;
  }

  long sum_v_exact = 0, sum_i_exact = 0;
  for (int n = start_idx; n < end_idx; n++) {
    sum_v_exact += raw_v_arr[n];
    sum_i_exact += raw_i_arr[n];
  }
  float v_offset = (float)sum_v_exact / cycle_samples;
  float i_offset = (float)sum_i_exact / cycle_samples;

  double sum_v_sq = 0.0, sum_i_sq = 0.0;
  for (int n = start_idx; n < end_idx; n++) {
    float v_inst = (float)raw_v_arr[n] - v_offset;
    float i_inst = (float)raw_i_arr[n] - i_offset;
    sum_v_sq += (double)(v_inst * v_inst);
    sum_i_sq += (double)(i_inst * i_inst);
  }

  double mean_v_sq = sum_v_sq / cycle_samples;
  double mean_i_sq = sum_i_sq / cycle_samples;

  if (mean_i_sq < 100.0) {
    const double NOISE_VARIANCE_I = 0.0;
    if (mean_i_sq > NOISE_VARIANCE_I) {
      mean_i_sq -= NOISE_VARIANCE_I;
    } else {
      mean_i_sq = 0.0;
    }
  }

  float v_calc_raw = (sqrt(mean_v_sq) / 4095.0f) * V_CAL;
  i_rms = (sqrt(mean_i_sq) / 4095.0f) * I_CAL;

  static int v_glitch_counter = 0;
  if (v_rms_stable > 180.0f && (v_calc_raw > 265.0f || v_calc_raw < 150.0f)) {
    v_glitch_counter++;
    if (v_glitch_counter > 3) {
      v_rms = v_calc_raw;
      v_glitch_counter = 0;
    } else {
      v_rms = v_rms_stable;
    }
  } else if (v_calc_raw < 50.0f) {
    v_rms = 0.0f;
    v_glitch_counter = 0;
  } else {
    v_rms = v_calc_raw;
    v_glitch_counter = 0;
  }

  double sum_p_inst = 0.0;
  int valid_p = 0;

  for (int n = start_idx; n < end_idx; n++) {
    int v_shifted_idx = n + PHASE_SAMPLE_SHIFT;
    if (v_shifted_idx >= 0 && v_shifted_idx < n_samples - 1) {
      float v0 = (float)raw_v_arr[v_shifted_idx] - v_offset;
      float v1 = (float)raw_v_arr[v_shifted_idx + 1] - v_offset;
      float v_aligned = v0 + (FINE_PHASE_TUNE * (v1 - v0));
      float i_inst = (float)raw_i_arr[n] - i_offset;
      sum_p_inst += (double)(v_aligned * i_inst);
      valid_p++;
    }
  }

  p_active = (valid_p > 0) ? ((sum_p_inst / valid_p) / (4095.0f * 4095.0f)) * (V_CAL * I_CAL) : 0.0f;

  if (p_active < 0.0f) {
    p_active = fabs(p_active);
  }

  if (i_rms < NO_LOAD_CURRENT_THRESHOLD || p_active < NO_LOAD_POWER_THRESHOLD) {
    i_rms = 0.0f;
    p_active = 0.0f;
  }

  p_apparent = v_rms * i_rms;

  if (p_active > p_apparent) {
    p_apparent = p_active;
  }

  if (i_rms == 0.0f || p_apparent < 0.5f) {
    power_factor = 0.0f;
    p_apparent = 0.0f;
  } else {
    power_factor = p_active / p_apparent;
    if (power_factor > 1.0f) power_factor = 1.0f;
  }
}

#endif
