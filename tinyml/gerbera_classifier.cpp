#include "gerbera_classifier.hpp"
#include <Arduino.h>

GerberaClassifier::GerberaClassifier() 
    : m_interpreter(nullptr), m_input_tensor(nullptr), m_output_tensor(nullptr), m_is_initialized(false) 
{
}

bool GerberaClassifier::begin() {
    const tflite::Model* model = tflite::GetModel(g_gerbera_model_data);
    if (model->version() != TFLITE_SCHEMA_VERSION) {
        Serial.printf("[TinyML Error] Model schema mismatch! Expected %d, got %d\n", TFLITE_SCHEMA_VERSION, model->version());
        return false;
    }

    static tflite::AllOpsResolver resolver;
    static tflite::MicroInterpreter static_interpreter(
        model, resolver, m_tensor_arena, TENSOR_ARENA_SIZE
    );
    m_interpreter = &static_interpreter;

    TfLiteStatus allocate_status = m_interpreter->AllocateTensors();
    if (allocate_status != kTfLiteOk) {
        Serial.println("[TinyML Error] AllocateTensors() failed! Consider increasing TENSOR_ARENA_SIZE.");
        return false;
    }

    m_input_tensor = m_interpreter->input(0);
    m_output_tensor = m_interpreter->output(0);
    m_is_initialized = true;
    Serial.printf("[TinyML] Gerbera Classifier initialized successfully! Arena used: %u bytes\n", 
                  (unsigned int)m_interpreter->arena_used_bytes());
    return true;
}

GerberaClassifier::PredictionResult GerberaClassifier::predict(
    float co2_ppm, float temp_c, float rh_pct, 
    float co2_diff_5m, float temp_diff_5m, float rh_diff_5m, 
    bool is_daytime
) {
    PredictionResult result = {};
    if (!m_is_initialized) return result;

    float vpd = compute_vpd(temp_c, rh_pct);
    result.vpd_kpa = vpd;

    // 8-dimensional raw input vector
    float raw_features[8] = {
        co2_ppm, temp_c, rh_pct, vpd,
        co2_diff_5m, temp_diff_5m, rh_diff_5m,
        is_daytime ? 1.0f : 0.0f
    };

    // Standardize features using embedded parameters
    for (int i = 0; i < 8; i++) {
        m_input_tensor->data.f[i] = (raw_features[i] - GERBERA_FEATURE_MEANS[i]) / GERBERA_FEATURE_STDS[i];
    }

    uint32_t t_start = micros();
    TfLiteStatus invoke_status = m_interpreter->Invoke();
    result.latency_us = micros() - t_start;

    if (invoke_status != kTfLiteOk) {
        Serial.println("[TinyML Error] Invoke() failed!");
        return result;
    }

    int best_class = 0;
    float max_prob = -1.0f;
    for (int c = 0; c < GERBERA_NUM_CLASSES; c++) {
        float p = m_output_tensor->data.f[c];
        result.probabilities[c] = p;
        if (p > max_prob) {
            max_prob = p;
            best_class = c;
        }
    }

    result.alert_code = (GerberaAlertClass)best_class;
    result.class_name = GERBERA_CLASS_NAMES[best_class];
    result.confidence = max_prob;
    return result;
}
