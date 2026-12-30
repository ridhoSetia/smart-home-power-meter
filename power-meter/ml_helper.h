#ifndef ML_HELPER_H
#define ML_HELPER_H

#include "config.h"
#include "display.h"

void build_features(float* features) {
  features[0] = energy_buffer_15m[buffer_idx];
  features[1] = energy_buffer_15m[(buffer_idx - 1 + BUFFER_SIZE) % BUFFER_SIZE];
  features[2] = energy_buffer_15m[(buffer_idx - 2 + BUFFER_SIZE) % BUFFER_SIZE];
  features[3] = energy_buffer_15m[(buffer_idx - 3 + BUFFER_SIZE) % BUFFER_SIZE];

  float sum_6h = 0.0f;
  for (int k = 0; k < 24; k++) {
    int idx = (buffer_idx - 1 - k + BUFFER_SIZE * 2) % BUFFER_SIZE;
    sum_6h += energy_buffer_15m[idx];
  }
  features[4] = sum_6h / 24.0f;

  features[5] = energy_buffer_15m[(buffer_idx + 1) % BUFFER_SIZE];

  struct tm timeinfo;
  float hour_dec = 12.0f;
  if (getTimeNonBlocking(&timeinfo)) {
    hour_dec = timeinfo.tm_hour + (timeinfo.tm_min / 60.0f);
  }
  features[6] = sinf(2.0f * PI * hour_dec / 24.0f);
  features[7] = cosf(2.0f * PI * hour_dec / 24.0f);
}

void warmupTinyMLWithCurrentLoad() {
  float active_kw = (p_active_stable > 0.05f) ? (p_active_stable / 1000.0f) : 0.060f;
  float initial_energy_15m = active_kw * 0.25f;

  for (int i = 0; i < BUFFER_SIZE; i++) {
    energy_buffer_15m[i] = initial_energy_15m;
  }

  float features[8];
  build_features(features);
  tinyml_predict(features, predicted_q);

  is_ml_warmed_up = true;
}

#endif
