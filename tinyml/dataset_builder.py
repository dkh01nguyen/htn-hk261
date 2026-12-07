"""
Dataset Builder and Preprocessor for Gerbera Greenhouse Microclimate TinyML
Combines Real Dataset (greenhouse_dataset_cc.csv) and Synthetic HCM Weather (Open-Meteo)
with 70:30 mixing / split and StandardScaler normalization.

8 Input Features (X):
1. co2 (ppm)
2. temp (degC)
3. rh (%)
4. vpd (kPa)
5. co2_diff (ppm / 5min)
6. temp_diff (degC / 5min)
7. rh_diff (% / 5min)
8. is_daytime (0 or 1)

5 Physiological Early-Warning Target Labels (y at t + 15 min):
0: OPTIMAL
1: STOMATAL_CLOSURE (T > 30 degC or VPD > 1.6 kPa) - Priority 1
2: FUNGAL_RISK (RH > 88% or VPD < 0.4 kPa) - Priority 2
3: CO2_STARVATION (is_daytime=1 and VPD <= 1.6 and CO2 < 350 ppm) - Priority 3
4: CO2_EXCESS (is_daytime=1 & CO2 > 1500 ppm, or night & CO2 > 800 ppm) - Priority 4
"""

import os
import requests
import numpy as np
import pandas as pd
from sklearn.model_selection import train_test_split
from sklearn.preprocessing import StandardScaler

FEATURE_COLS = ["co2", "temp", "rh", "vpd", "co2_diff", "temp_diff", "rh_diff", "is_daytime"]
CLASS_NAMES = ["OPTIMAL", "STOMATAL_CLOSURE", "FUNGAL_RISK", "CO2_STARVATION", "CO2_EXCESS"]

def calculate_vpd(temp_c, rh_percent):
    """
    Saturated Vapor Pressure: SVP = 0.61078 * exp((17.27 * T) / (T + 237.3))
    VPD = SVP * (1 - RH / 100) (kPa)
    """
    svp = 0.61078 * np.exp((17.27 * temp_c) / (temp_c + 237.3))
    vpd = svp * (1.0 - (rh_percent / 100.0))
    return np.maximum(0.0, vpd)

def label_dataframe(df, shift_steps=3):
    """
    Assigns early warning labels at t + 15 minutes (shift -3 steps x 5 min).
    Enforces physiological priorities 1 -> 4.
    """
    f_co2 = df["co2"].shift(-shift_steps)
    f_temp = df["temp"].shift(-shift_steps)
    f_rh = df["rh"].shift(-shift_steps)
    f_vpd = df["vpd"].shift(-shift_steps)
    f_day = df["is_daytime"].shift(-shift_steps)

    cond_1_stomatal = (f_temp > 30.0) | (f_vpd > 1.6)
    cond_2_fungal = (f_rh > 88.0) | (f_vpd < 0.4)
    cond_3_co2_low = (f_day == 1) & (f_vpd <= 1.6) & (f_co2 < 350.0)
    cond_4_co2_high = ((f_day == 1) & (f_co2 > 1500.0)) | ((f_day == 0) & (f_co2 > 800.0))

    df["label"] = np.select(
        [cond_1_stomatal, cond_2_fungal, cond_3_co2_low, cond_4_co2_high],
        [1, 2, 3, 4],
        default=0
    )
    return df.iloc[:-shift_steps].copy()

def load_real_dataset(csv_path):
    """
    Loads and preprocesses real greenhouse sensor dataset (greenhouse_dataset_cc.csv).
    Resamples to 5-minute intervals, computes VPD and diffs.
    """
    print(f"[Real Data] Loading from {csv_path}...")
    df = pd.read_csv(csv_path)
    df["timestamp"] = pd.to_datetime(df["created_at"])
    df = df[["timestamp", "temp", "hum", "co2_ppm"]].dropna()
    df = df.rename(columns={"hum": "rh", "co2_ppm": "co2"})
    
    # Resample to 5-minute intervals (matching ESP32 reading cycle)
    df = df.set_index("timestamp").resample("5min").mean().interpolate(method="linear").reset_index()
    
    df["hour"] = df["timestamp"].dt.hour
    df["is_daytime"] = ((df["hour"] >= 6) & (df["hour"] <= 18)).astype(int)
    
    df["vpd"] = calculate_vpd(df["temp"], df["rh"]).round(3)
    df["co2_diff"] = df["co2"].diff(1).fillna(0).round(2)
    df["temp_diff"] = df["temp"].diff(1).fillna(0).round(2)
    df["rh_diff"] = df["rh"].diff(1).fillna(0).round(2)
    
    df = label_dataframe(df, shift_steps=3)
    df["source"] = "real_greenhouse_cc"
    
    cols = ["timestamp", "source"] + FEATURE_COLS + ["label"]
    df = df[cols].dropna().copy()
    print(f"[Real Data] Processed {len(df)} samples.")
    print("Label distribution in Real Data:\n", df["label"].value_counts().sort_index().to_dict())
    return df

def generate_hcm_dataset(cache_csv="hcm_weather_2024.csv"):
    """
    Generates synthetic greenhouse dataset based on HCMC 2024 weather from Open-Meteo API.
    Uses local cache if available to prevent repeated API calls.
    """
    if os.path.exists(cache_csv):
        print(f"[HCM Syn] Loading cached data from {cache_csv}...")
        df = pd.read_csv(cache_csv)
        df["timestamp"] = pd.to_datetime(df["timestamp"])
        return df

    print("[HCM Syn] Fetching Open-Meteo archive for Ho Chi Minh City (2024)...")
    url = "https://archive-api.open-meteo.com/v1/archive"
    params = {
        "latitude": 10.8231,
        "longitude": 106.6297,
        "start_date": "2024-01-01",
        "end_date": "2024-12-31",
        "hourly": "temperature_2m,relative_humidity_2m,shortwave_radiation",
        "timezone": "Asia/Bangkok"
    }
    res = requests.get(url, params=params)
    res.raise_for_status()
    hourly = res.json()["hourly"]

    df_hourly = pd.DataFrame({
        "timestamp": pd.to_datetime(hourly["time"]),
        "out_temp": hourly["temperature_2m"],
        "out_rh": hourly["relative_humidity_2m"],
        "radiation": hourly["shortwave_radiation"]
    }).set_index("timestamp")

    # Resample to 5-minute intervals
    df = df_hourly.resample("5min").interpolate(method="linear").reset_index()
    rng = np.random.default_rng(99)
    n = len(df)

    df["hour"] = df["timestamp"].dt.hour
    df["is_daytime"] = ((df["hour"] >= 6) & (df["hour"] <= 18)).astype(int)

    # Microclimate indoor greenhouse thermal effect
    greenhouse_heat = (df["radiation"] / 850.0) * rng.uniform(2.0, 5.5, size=n)
    df["temp"] = (df["out_temp"] + greenhouse_heat + rng.normal(0, 0.25, size=n)).round(2)
    df["rh"] = np.clip(
        df["out_rh"] - (greenhouse_heat * 1.8) + rng.uniform(2.0, 8.0, size=n) + rng.normal(0, 1.0, size=n),
        35.0, 99.0
    ).round(2)

    # Simulated CO2 dynamics
    enrichment_flag = (rng.random(size=n // 288 + 1) < 0.25).repeat(288)[:n]
    photosynthesis_draw = (df["radiation"] / 800.0) * rng.uniform(40, 115, size=n)
    night_respiration = (1 - df["is_daytime"]) * rng.uniform(120, 480, size=n)

    base_co2 = np.where(
        (df["is_daytime"] == 1) & enrichment_flag,
        rng.uniform(750, 1650, size=n),
        420.0 - photosynthesis_draw + night_respiration
    )
    df["co2"] = np.clip(base_co2 + rng.normal(0, 8.0, size=n), 280.0, 2200.0).round(1)

    df["vpd"] = calculate_vpd(df["temp"], df["rh"]).round(3)
    df["co2_diff"] = df["co2"].diff(1).fillna(0).round(2)
    df["temp_diff"] = df["temp"].diff(1).fillna(0).round(2)
    df["rh_diff"] = df["rh"].diff(1).fillna(0).round(2)

    df = label_dataframe(df, shift_steps=3)
    df["source"] = "syn_hcm_2024"

    cols = ["timestamp", "source"] + FEATURE_COLS + ["label"]
    df = df[cols].dropna().copy()
    
    df.to_csv(cache_csv, index=False)
    print(f"[HCM Syn] Saved {len(df)} samples to {cache_csv}")
    print("Label distribution in HCM Syn Data:\n", df["label"].value_counts().sort_index().to_dict())
    return df

def combine_and_prepare_dataset(
    real_csv_path,
    output_combined_csv="gerbera_combined_dataset.csv",
    hcm_cache_csv="hcm_weather_2024.csv",
    combine_ratio=(0.7, 0.3),
    test_size=0.30,
    random_state=42
):
    """
    Combines Real Dataset and Synthetic HCM data.
    - combine_ratio: (0.7, 0.3) -> 70% Real and 30% Synthetic in the final merged training set.
    - test_size: 0.30 -> 70% Train, 30% Test split.
    - Standardizes all 8 features using StandardScaler (fit on train, transform on test).
    """
    df_real = load_real_dataset(real_csv_path)
    df_hcm = generate_hcm_dataset(hcm_cache_csv)

    n_real_total = len(df_real)
    
    # Target combined set with 70% Real : 30% Synthetic
    # If 70% is n_real_total, then 30% is n_real_total * (0.3 / 0.7)
    target_syn_samples = int(n_real_total * (combine_ratio[1] / combine_ratio[0]))
    
    # Stratified sampling from df_hcm to preserve class balance (especially rare classes)
    if target_syn_samples < len(df_hcm):
        # Sample proportionally per class
        df_hcm_sampled = df_hcm.groupby("label", group_keys=False).apply(
            lambda x: x.sample(int(np.ceil(len(x) * (target_syn_samples / len(df_hcm)))), random_state=random_state)
        ).sample(n=target_syn_samples, random_state=random_state)
    else:
        df_hcm_sampled = df_hcm

    print(f"[Merge] Combining {len(df_real)} Real samples ({combine_ratio[0]*100:.0f}%) and {len(df_hcm_sampled)} HCM Synthetic samples ({combine_ratio[1]*100:.0f}%)...")
    df_combined = pd.concat([df_real, df_hcm_sampled], ignore_index=True)
    df_combined = df_combined.sample(frac=1.0, random_state=random_state).reset_index(drop=True)

    df_combined.to_csv(output_combined_csv, index=False)
    print(f"[Merge] Total combined dataset size: {len(df_combined)} samples.")
    print("Combined label counts:\n", df_combined["label"].value_counts().sort_index().to_dict())

    # Features and labels
    X = df_combined[FEATURE_COLS].values.astype(np.float32)
    y = df_combined["label"].values.astype(np.int32)

    # 70:30 Train / Test Split
    print(f"\n[Split] Splitting Train:Test with ratio {(1-test_size)*100:.0f}:{test_size*100:.0f} (stratified)...")
    X_train, X_test, y_train, y_test = train_test_split(
        X, y, test_size=test_size, random_state=random_state, stratify=y
    )

    print(f"Train samples: {len(X_train)} | Test samples: {len(X_test)}")

    # Normalization using StandardScaler
    print("[Scale] Normalizing with StandardScaler (fit on train, transform on test)...")
    scaler = StandardScaler()
    X_train_scaled = scaler.fit_transform(X_train).astype(np.float32)
    X_test_scaled = scaler.transform(X_test).astype(np.float32)

    means = [float(m) for m in scaler.mean_]
    stds = [float(s) for s in scaler.scale_]

    print("Scaler Means (8 features):", [round(m, 4) for m in means])
    print("Scaler Stds  (8 features):", [round(s, 4) for s in stds])

    return {
        "df_combined": df_combined,
        "X_train": X_train,
        "X_test": X_test,
        "X_train_scaled": X_train_scaled,
        "X_test_scaled": X_test_scaled,
        "y_train": y_train,
        "y_test": y_test,
        "scaler": scaler,
        "means": means,
        "stds": stds,
        "feature_cols": FEATURE_COLS,
        "class_names": CLASS_NAMES
    }

if __name__ == "__main__":
    real_csv = r"E:\File\hoc\BK\261-HTN\BTL\greenhouse_dataset_cc.csv"
    res = combine_and_prepare_dataset(real_csv)
    print("Dataset preparation completed successfully!")
