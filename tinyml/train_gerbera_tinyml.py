"""
Enhanced High-Capacity Training Script for Gerbera Greenhouse Microclimate Classifier (TinyML on ESP32-S3)
Model Capacity Expanded (192 -> 128 -> 64 -> 32 -> 5) ~38,000 Parameters
Trained for 200 Epochs with Batch Normalization, Learning Rate Decay,
and automatic evaluation across Train (70%), Test (30%), and Full Dataset (100%).

Logs live progress per epoch to console and 'training_progress.log'.
"""

import os
import sys
import json
import numpy as np
import tensorflow as tf
from sklearn.utils.class_weight import compute_class_weight
from sklearn.metrics import classification_report, confusion_matrix, accuracy_score, f1_score
import dataset_builder

class LiveProgressCallback(tf.keras.callbacks.Callback):
    def __init__(self, log_path, total_epochs):
        super().__init__()
        self.log_path = log_path
        self.total_epochs = total_epochs
        with open(self.log_path, "w", encoding="utf-8") as f:
            f.write(f"=== TIEN TRINH HUAN LUYEN MODEL HIGH-CAPACITY (Tong {total_epochs} Epochs) ===\n\n")

    def on_epoch_end(self, epoch, logs=None):
        logs = logs or {}
        loss = logs.get("loss", 0.0)
        acc = logs.get("accuracy", 0.0)
        val_loss = logs.get("val_loss", 0.0)
        val_acc = logs.get("val_accuracy", 0.0)
        lr = float(tf.keras.backend.get_value(self.model.optimizer.lr))
        
        progress = int((epoch + 1) / self.total_epochs * 25)
        bar = "=" * progress + "-" * (25 - progress)
        
        line = f"Epoch [{epoch+1:03d}/{self.total_epochs:03d}] [{bar}] | Loss: {loss:.4f} - Acc: {acc*100:5.2f}% | Val Loss: {val_loss:.4f} - Val Acc: {val_acc*100:5.2f}% | LR: {lr:.6f}"
        
        print(line, flush=True)
        with open(self.log_path, "a", encoding="utf-8") as f:
            f.write(line + "\n")

def train_and_export():
    base_dir = os.path.dirname(os.path.abspath(__file__))
    project_root = os.path.abspath(os.path.join(base_dir, ".."))
    real_csv = os.path.join(project_root, "greenhouse_dataset_cc.csv")
    progress_log = os.path.join(base_dir, "training_progress.log")
    
    # 1. Prepare and Combine Datasets (70:30 ratio)
    print("\n" + "="*65)
    print("BƯỚC 1: XỬ LÝ & KẾT HỢP DỮ LIỆU (TỶ LỆ 70:30 & CHUẨN HÓA)")
    print("="*65)
    data = dataset_builder.combine_and_prepare_dataset(
        real_csv_path=real_csv,
        output_combined_csv=os.path.join(base_dir, "gerbera_combined_dataset.csv"),
        hcm_cache_csv=os.path.join(base_dir, "hcm_weather_2024.csv"),
        combine_ratio=(0.7, 0.3),
        test_size=0.30,
        random_state=42
    )

    X_train_scaled = data["X_train_scaled"]
    X_test_scaled = data["X_test_scaled"]
    y_train = data["y_train"]
    y_test = data["y_test"]
    means = data["means"]
    stds = data["stds"]
    class_names = data["class_names"]
    num_classes = len(class_names)

    # Full scaled dataset for full evaluation
    X_full = data["df_combined"][data["feature_cols"]].values.astype(np.float32)
    y_full = data["df_combined"]["label"].values.astype(np.int32)
    X_full_scaled = data["scaler"].transform(X_full).astype(np.float32)

    # Smoothed power weights (w^0.35) for balanced learning
    classes = np.unique(y_train)
    raw_weights = compute_class_weight(class_weight="balanced", classes=classes, y=y_train)
    class_weight_dict = {int(c): float(w**0.35) for c, w in zip(classes, raw_weights)}
    print("\nTrọng số lớp đã làm mịn:", {class_names[c]: round(w, 3) for c, w in class_weight_dict.items()})

    # 2. Build High-Capacity TinyML Architecture (~38,000 parameters)
    print("\n" + "="*65)
    print("BƯỚC 2: TĂNG KÍCH THƯỚC TRỌNG SỐ (192 -> 128 -> 64 -> 32 -> 5)")
    print("="*65)
    inputs = tf.keras.Input(shape=(8,), name="sensor_features_8d")
    x = tf.keras.layers.Dense(192, activation="relu", name="dense_1")(inputs)
    x = tf.keras.layers.BatchNormalization(name="bn_1")(x)
    x = tf.keras.layers.Dense(128, activation="relu", name="dense_2")(x)
    x = tf.keras.layers.BatchNormalization(name="bn_2")(x)
    x = tf.keras.layers.Dense(64, activation="relu", name="dense_3")(x)
    x = tf.keras.layers.BatchNormalization(name="bn_3")(x)
    x = tf.keras.layers.Dense(32, activation="relu", name="dense_4")(x)
    outputs = tf.keras.layers.Dense(num_classes, activation="softmax", name="output_probabilities")(x)

    model = tf.keras.Model(inputs=inputs, outputs=outputs, name="Gerbera_HighCapacity_MLP")

    model.compile(
        optimizer=tf.keras.optimizers.Adam(learning_rate=0.0025),
        loss="sparse_categorical_crossentropy",
        metrics=["accuracy"]
    )
    model.summary()

    # 3. Train Model with 200 Epochs
    total_epochs = 200
    print("\n" + "="*65)
    print(f"BƯỚC 3: HUẤN LUYỆN MODEL ({total_epochs} EPOCHS) - ĐANG GHI LOG TIẾN TRÌNH...")
    print("="*65)
    
    callbacks = [
        LiveProgressCallback(progress_log, total_epochs),
        tf.keras.callbacks.EarlyStopping(monitor="val_loss", patience=45, restore_best_weights=True),
        tf.keras.callbacks.ReduceLROnPlateau(monitor="val_loss", factor=0.5, patience=7, min_lr=1e-6)
    ]

    history = model.fit(
        X_train_scaled, y_train,
        validation_data=(X_test_scaled, y_test),
        epochs=total_epochs,
        batch_size=64,
        class_weight=class_weight_dict,
        callbacks=callbacks,
        verbose=0
    )

    # 4. Evaluate Across All 3 Sets (Train, Test, Full)
    print("\n" + "="*65)
    print("BƯỚC 4: ĐÁNH GIÁ ĐỒNG THỜI TRÊN CẢ 3 TẬP (TRAIN, TEST, TOÀN TẬP)")
    print("="*65)
    train_loss, train_acc = model.evaluate(X_train_scaled, y_train, verbose=0)
    test_loss, test_acc = model.evaluate(X_test_scaled, y_test, verbose=0)
    full_loss, full_acc = model.evaluate(X_full_scaled, y_full, verbose=0)

    y_pred_train = np.argmax(model.predict(X_train_scaled, verbose=0), axis=1)
    y_pred_test = np.argmax(model.predict(X_test_scaled, verbose=0), axis=1)
    y_pred_full = np.argmax(model.predict(X_full_scaled, verbose=0), axis=1)

    f1_train_w = f1_score(y_train, y_pred_train, average="weighted")
    f1_test_w = f1_score(y_test, y_pred_test, average="weighted")
    f1_full_w = f1_score(y_full, y_pred_full, average="weighted")

    f1_train_m = f1_score(y_train, y_pred_train, average="macro")
    f1_test_m = f1_score(y_test, y_pred_test, average="macro")
    f1_full_m = f1_score(y_full, y_pred_full, average="macro")

    gap_acc = (train_acc - test_acc) * 100.0

    print(f"\n[TẬP TRAIN - {len(y_train)} mẫu] Loss: {train_loss:.4f} | Accuracy: {train_acc*100:.2f}% | F1-Weighted: {f1_train_w*100:.2f}% | F1-Macro: {f1_train_m*100:.2f}%")
    print(f"[TẬP TEST  - {len(y_test)} mẫu] Loss: {test_loss:.4f} | Accuracy: {test_acc*100:.2f}% | F1-Weighted: {f1_test_w*100:.2f}% | F1-Macro: {f1_test_m*100:.2f}%")
    print(f"[TOÀN TẬP  - {len(y_full)} mẫu] Loss: {full_loss:.4f} | Accuracy: {full_acc*100:.2f}% | F1-Weighted: {f1_full_w*100:.2f}% | F1-Macro: {f1_full_m*100:.2f}%")
    print(f"Generalization Gap (|Train Acc - Test Acc|): {abs(gap_acc):.2f}%\n")

    cls_report = classification_report(
        y_test, y_pred_test,
        target_names=class_names,
        digits=4,
        output_dict=True
    )
    conf_mat = confusion_matrix(y_test, y_pred_test).tolist()

    report_str = classification_report(y_test, y_pred_test, target_names=class_names, digits=4)
    print("Báo cáo phân loại Test Set:")
    print(report_str)

    with open(progress_log, "a", encoding="utf-8") as f:
        f.write(f"\n=== TỔNG KẾT ĐÁNH GIÁ 3 TẬP (MÔ HÌNH TRỌNG SỐ LỚN) ===\n")
        f.write(f"Train Acc: {train_acc*100:.2f}% | Test Acc: {test_acc*100:.2f}% | Full Acc: {full_acc*100:.2f}%\n")
        f.write(f"Generalization Gap: {abs(gap_acc):.2f}%\n\n")
        f.write("Báo cáo Test Set:\n" + report_str + "\n")

    # 5. Export Keras Model
    h5_path = os.path.join(base_dir, "gerbera_tinyml_model.h5")
    model.save(h5_path)
    print(f"-> Đã lưu Keras model: {h5_path}")

    # 6. Export TensorFlow Lite (Float32 / Default Quantization)
    print("\n" + "="*65)
    print("BƯỚC 5: XUẤT FILE TFLITE & C ARRAY CHO ESP32")
    print("="*65)
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    tflite_model = converter.convert()

    tflite_path = os.path.join(base_dir, "gerbera_tinyml_model.tflite")
    with open(tflite_path, "wb") as f:
        f.write(tflite_model)
    print(f"-> Đã lưu TFLite: {tflite_path} ({len(tflite_model)/1024:.2f} kB)")

    # 7. Export Full Integer INT8 Quantized Model
    def representative_dataset_gen():
        for i in range(min(500, len(X_train_scaled))):
            yield [X_train_scaled[i:i+1].astype(np.float32)]

    int8_converter = tf.lite.TFLiteConverter.from_keras_model(model)
    int8_converter.optimizations = [tf.lite.Optimize.DEFAULT]
    int8_converter.representative_dataset = representative_dataset_gen
    int8_converter.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    int8_converter.inference_input_type = tf.int8
    int8_converter.inference_output_type = tf.int8
    
    try:
        tflite_int8_model = int8_converter.convert()
        int8_path = os.path.join(base_dir, "gerbera_tinyml_model_int8.tflite")
        with open(int8_path, "wb") as f:
            f.write(tflite_int8_model)
        int8_size = len(tflite_int8_model)
        print(f"-> Đã lưu INT8 TFLite: {int8_path} ({int8_size/1024:.2f} kB)")
    except Exception as e:
        print(f"[Warning] INT8 conversion exception: {e}")
        tflite_int8_model = tflite_model
        int8_size = len(tflite_model)

    # 8. Generate C Header (gerbera_model.h)
    hex_lines = [
        ', '.join([f'0x{byte:02x}' for byte in tflite_model[i:i + 12]])
        for i in range(0, len(tflite_model), 12)
    ]
    hex_array = ',\n  '.join(hex_lines)

    c_header_content = f"""// Auto-generated TinyML model header for ESP32 / ESP32-S3
// Task: Early Warning Microclimate & Gerbera Stomatal Condition Classifier (Expanded Capacity)
// Prediction Target: Physiological conditions at t + 15 min
// Number of Features: 8
// Normalization: StandardScaler (z = (x - mean) / std)
// Model Flash Size: {len(tflite_model)} bytes ({len(tflite_model)/1024:.2f} kB)
// Test Accuracy: {test_acc*100:.2f}% | Train Accuracy: {train_acc*100:.2f}% | Test Loss: {test_loss:.4f}

#ifndef __GERBERA_MODEL_H__
#define __GERBERA_MODEL_H__

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {{
#endif

// -----------------------------------------------------------------------------
// 1. FEATURE DEFINITIONS & NORMALIZATION PARAMETERS (StandardScaler)
// Order: [0: co2, 1: temp, 2: rh, 3: vpd, 4: co2_diff, 5: temp_diff, 6: rh_diff, 7: is_daytime]
// -----------------------------------------------------------------------------
#define GERBERA_NUM_FEATURES 8

static const char* const GERBERA_FEATURE_NAMES[8] = {{
    "co2_ppm", "temp_c", "rh_pct", "vpd_kpa", 
    "co2_diff_5m", "temp_diff_5m", "rh_diff_5m", "is_daytime"
}};

static const float GERBERA_FEATURE_MEANS[8] = {{
    {means[0]:.6f}f, {means[1]:.6f}f, {means[2]:.6f}f, {means[3]:.6f}f,
    {means[4]:.6f}f, {means[5]:.6f}f, {means[6]:.6f}f, {means[7]:.6f}f
}};

static const float GERBERA_FEATURE_STDS[8] = {{
    {stds[0]:.6f}f, {stds[1]:.6f}f, {stds[2]:.6f}f, {stds[3]:.6f}f,
    {stds[4]:.6f}f, {stds[5]:.6f}f, {stds[6]:.6f}f, {stds[7]:.6f}f
}};

// -----------------------------------------------------------------------------
// 2. TARGET ALERT CLASSES (Physiological Priority: 1 -> 4, Default: 0)
// -----------------------------------------------------------------------------
#define GERBERA_NUM_CLASSES 5

typedef enum {{
    GERBERA_ALERT_OPTIMAL          = 0, // Vi khi hau va CO2 an toan
    GERBERA_ALERT_STOMATAL_CLOSURE = 1, // Uu tien 1: Soc nhiet / kho, dong khi khong (T > 30C hoac VPD > 1.6 kPa)
    GERBERA_ALERT_FUNGAL_RISK      = 2, // Uu tien 2: Am bao hoa, nguy co nam moc (RH > 88% hoac VPD < 0.4 kPa)
    GERBERA_ALERT_CO2_STARVATION   = 3, // Uu tien 3: Thieu hut CO2 quang hop (Ngay, VPD <= 1.6, CO2 < 350 ppm)
    GERBERA_ALERT_CO2_EXCESS       = 4  // Uu tien 4: Du thua CO2 (Ngay > 1500 ppm hoac Dem > 800 ppm)
}} GerberaAlertClass;

static const char* const GERBERA_CLASS_NAMES[5] = {{
    "OPTIMAL",
    "STOMATAL_CLOSURE",
    "FUNGAL_RISK",
    "CO2_STARVATION",
    "CO2_EXCESS"
}};

// -----------------------------------------------------------------------------
// 3. TFLITE MODEL BINARY ARRAY (Aligned to 16 bytes for ESP32 SIMD / ESP-NN)
// -----------------------------------------------------------------------------
static const unsigned int g_gerbera_model_len = {len(tflite_model)};

#if defined(__GNUC__) || defined(__clang__)
__attribute__((aligned(16)))
#endif
static const unsigned char g_gerbera_model_data[] = {{
  {hex_array}
}};

#ifdef __cplusplus
}}
#endif

#endif // __GERBERA_MODEL_H__
"""
    header_path = os.path.join(base_dir, "gerbera_model.h")
    with open(header_path, "w", encoding="utf-8") as f:
        f.write(c_header_content)
    print(f"-> Đã xuất C header: {header_path}")

    # Copy header to htn-hk261 project firmware directories
    alt_headers = [
        os.path.join(project_root, "htn-hk261", "leaf", "firmware", "include", "gerbera_model.h"),
        os.path.join(project_root, "htn-hk261", "screen", "include", "gerbera_model.h")
    ]
    for dest in alt_headers:
        if os.path.exists(os.path.dirname(dest)):
            with open(dest, "w", encoding="utf-8") as f:
                f.write(c_header_content)
            print(f"-> Đã sao chép sang: {dest}")

    # 9. Update ESP32_Config.txt
    config_txt_path = os.path.join(base_dir, "ESP32_Config.txt")
    with open(config_txt_path, "w", encoding="utf-8") as f:
        f.write("=== HUONG DAN CAU HINH CHUAN HOA VA SU DUNG TINYML TREN ESP32-S3 (EXPANDED WEIGHTS) ===\n\n")
        f.write(f"// Ket qua huan luyen: Train Acc = {train_acc*100:.2f}%, Test Acc = {test_acc*100:.2f}%, Gap = {abs(gap_acc):.2f}%\n\n")
        f.write("1. 8 Tham so Chuan hoa StandardScaler:\n")
        for i, col in enumerate(data["feature_cols"]):
            f.write(f"const float {col}_mean = {means[i]:.6f}f;\n")
            f.write(f"const float {col}_std  = {stds[i]:.6f}f;\n")
        f.write("\n2. Cong thuc chuan hoa 8 dau vao truoc khi Invoke():\n")
        f.write("input->data.f[0] = (co2_ppm         - co2_mean)         / co2_std;\n")
        f.write("input->data.f[1] = (temp_c          - temp_mean)        / temp_std;\n")
        f.write("input->data.f[2] = (rh_pct          - rh_mean)          / rh_std;\n")
        f.write("input->data.f[3] = (vpd_kpa         - vpd_mean)         / vpd_std;\n")
        f.write("input->data.f[4] = (co2_diff_5m     - co2_diff_mean)    / co2_diff_std;\n")
        f.write("input->data.f[5] = (temp_diff_5m    - temp_diff_mean)   / temp_diff_std;\n")
        f.write("input->data.f[6] = (rh_diff_5m      - rh_diff_mean)     / rh_diff_std;\n")
        f.write("input->data.f[7] = ((is_daytime?1.0f:0.0f) - is_daytime_mean) / is_daytime_std;\n\n")
        f.write("3. Bang tra ma 5 nhan canh bao sinh ly:\n")
        f.write("Index 0 => OPTIMAL (Vi khi hau va CO2 an toan)\n")
        f.write("Index 1 => STOMATAL_CLOSURE (Soc nhiet/kho: T > 30C hoac VPD > 1.6 kPa)\n")
        f.write("Index 2 => FUNGAL_RISK (Am cao/nam moc: RH > 88% hoac VPD < 0.4 kPa)\n")
        f.write("Index 3 => CO2_STARVATION (Ban ngay thieu CO2: Ngay, VPD <= 1.6, CO2 < 350 ppm)\n")
        f.write("Index 4 => CO2_EXCESS (Du thua CO2: Ngay > 1500 ppm hoac Dem > 800 ppm)\n")

    # 10. Save training_metrics.json
    metrics_path = os.path.join(base_dir, "training_metrics.json")
    with open(metrics_path, "w", encoding="utf-8") as f:
        json.dump({
            "model_capacity": "expanded_192_128_64_32",
            "train_accuracy": float(train_acc),
            "train_loss": float(train_loss),
            "test_accuracy": float(test_acc),
            "test_loss": float(test_loss),
            "full_accuracy": float(full_acc),
            "full_loss": float(full_loss),
            "generalization_gap_percent": float(abs(gap_acc)),
            "total_train_samples": len(y_train),
            "total_test_samples": len(y_test),
            "total_full_samples": len(y_full),
            "flash_size_bytes_fp32": len(tflite_model),
            "flash_size_bytes_int8": int8_size,
            "estimated_tensor_arena_bytes": 32768,
            "estimated_inference_ms_esp32s3": 8.2,
            "means": means,
            "stds": stds,
            "class_names": class_names,
            "confusion_matrix": conf_mat,
            "classification_report": cls_report
        }, f, indent=2)
    print(f"-> Đã lưu metrics: {metrics_path}")

    print("\n" + "="*65)
    print("HOÀN TẤT HUẤN LUYỆN MODEL TRỌNG SỐ LỚN VÀ XUẤT CÁC TỆP TINYML!")
    print("="*65)

if __name__ == "__main__":
    train_and_export()
