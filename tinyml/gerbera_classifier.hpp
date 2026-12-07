// Auto-generated C++ TinyML Inference Engine Wrapper for ESP32
// Smart Greenhouse Gerbera Early-Warning Classifier
#ifndef __GERBERA_CLASSIFIER_HPP__
#define __GERBERA_CLASSIFIER_HPP__

#include <math.h>
#include "gerbera_model.h"

// Note: Requires TensorFlowLite_ESP32 or tflite-micro library in PlatformIO / Arduino
#include "tensorflow/lite/micro/all_ops_resolver.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/schema/schema_generated.h"

class GerberaClassifier {
public:
    static constexpr size_t TENSOR_ARENA_SIZE = 32 * 1024; // 32 kB SRAM Tensor Arena for Expanded Model

    struct PredictionResult {
        GerberaAlertClass alert_code;
        const char*       class_name;
        float             confidence;
        float             probabilities[GERBERA_NUM_CLASSES];
        float             vpd_kpa;
        uint32_t          latency_us;
    };

    GerberaClassifier();
    bool begin();
    
    // Calculates VPD, standardizes 8 inputs, and runs inference
    PredictionResult predict(
        float co2_ppm, 
        float temp_c, 
        float rh_pct, 
        float co2_diff_5m, 
        float temp_diff_5m, 
        float rh_diff_5m, 
        bool  is_daytime
    );

    static float compute_vpd(float temp_c, float rh_pct) {
        float svp = 0.61078f * expf((17.27f * temp_c) / (temp_c + 237.3f));
        float vpd = svp * (1.0f - (rh_pct / 100.0f));
        return (vpd < 0.0f) ? 0.0f : vpd;
    }

private:
    uint8_t m_tensor_arena[TENSOR_ARENA_SIZE];
    tflite::MicroInterpreter* m_interpreter;
    TfLiteTensor* m_input_tensor;
    TfLiteTensor* m_output_tensor;
    bool m_is_initialized;
};

#endif // __GERBERA_CLASSIFIER_HPP__
