import pymysql
from flask import Flask, request, jsonify
import pandas as pd
from sklearn.ensemble import RandomForestClassifier
from sklearn.model_selection import train_test_split
import joblib
import os

# =============================
# MySQL Connection
# =============================
con = pymysql.connect(
    host='localhost',
    user='root',
    passwd='root',
    port=3306,
    charset='utf8',
    autocommit=True
)

# =============================
# Database Setup
# =============================
with con.cursor() as cursor:
    cursor.execute("CREATE DATABASE IF NOT EXISTS land")
    cursor.execute("USE land")
    cursor.execute("DROP TABLE IF EXISTS land_1")
    cursor.execute("""
        CREATE TABLE land_1 (
            id INT AUTO_INCREMENT PRIMARY KEY,
            soil VARCHAR(10),
            vibration VARCHAR(20),
            accX FLOAT,
            accY FLOAT,
            accZ FLOAT,
            gyroX FLOAT,
            gyroY FLOAT,
            gyroZ FLOAT,
            moisture FLOAT,
            rain TINYINT,
            flood TINYINT,
            emergency TINYINT,
            temperature VARCHAR(10),
            humidity VARCHAR(10),
            landslide_prediction TINYINT
        )
    """)
    con.commit()

print("✅ MySQL table ready")

# =============================
# Load/Train ML Model
# =============================
MODEL_FILE = "landslide_model.pkl"

if os.path.exists(MODEL_FILE):
    model = joblib.load(MODEL_FILE)
    print("✅ Model loaded")
else:
    df = pd.read_csv("landslide_dataset_acc_gyro.csv")

    X = df[['ax','ay','az','gx','gy','gz','vibration','moisture']]
    y = df['landslide']

    X_train, X_test, y_train, y_test = train_test_split(
        X, y, test_size=0.2, random_state=42
    )

    model = RandomForestClassifier(n_estimators=100, random_state=42)
    model.fit(X_train, y_train)

    joblib.dump(model, MODEL_FILE)
    print("✅ Model trained & saved")

# =============================
# Flask App
# =============================
app = Flask(__name__)

@app.route('/predict', methods=['POST'])
def predict():
    try:
        data = request.get_json(force=True)

        # ===== Read Sensor Values =====
        ax = float(data.get("ax", 0))
        ay = float(data.get("ay", 0))
        az = float(data.get("az", 0))

        gx = float(data.get("gx", 0))
        gy = float(data.get("gy", 0))
        gz = float(data.get("gz", 0))

        vibration = int(data.get("vibration", 1))  # 0 = Detected, 1 = Not detected
        moisture = float(data.get("moisture", 0))

        rain = int(data.get("rain", 0))
        flood = int(data.get("flood", 0))
        emergency = int(data.get("emergency", 0))

        temperature = str(data.get("temperature", "0"))
        humidity = str(data.get("humidity", "0"))

        vibration_str = " Not Detected" if vibration == 0 else " Detected"
        soil = "Wet" if moisture < 4000 else "Dry"

        # ===== Terminal Monitoring Print =====
        print("\n================ SENSOR DATA RECEIVED ================")
        print(f"ACC  → AX:{ax:.2f}  AY:{ay:.2f}  AZ:{az:.2f}")
        print(f"GYRO → GX:{gx:.2f} GY:{gy:.2f} GZ:{gz:.2f}")
        print(f"Soil Moisture : {moisture}  ({soil})")
        print(f"Vibration     : {vibration} ({vibration_str})")
        print(f"Rain Sensor   : {rain}")
        print(f"Flood Switch  : {flood}")
        print(f"Emergency Btn : {emergency}")
        print(f"Temperature   : {temperature}")
        print(f"Humidity      : {humidity}")
        print("======================================================")


        # ===== Model Prediction =====
        Xnew = pd.DataFrame([{
            'ax': ax, 'ay': ay, 'az': az,
            'gx': gx, 'gy': gy, 'gz': gz,
            'vibration': vibration,
            'moisture': moisture
        }])

        prediction = int(model.predict(Xnew)[0])

        # ===== Print Prediction to Terminal =====
        if prediction == 1:
            print("🔥 PREDICTION : LANDSLIDE DETECTED!")
        else:
            print("✅ PREDICTION : Stable (No Landslide)")

        print("======================================================\n")

        # ===== Save to MySQL =====
        with con.cursor() as cursor:
            cursor.execute("""
                INSERT INTO land_1
                (soil, vibration, accX, accY, accZ, gyroX, gyroY, gyroZ,
                 moisture, rain, flood, emergency, temperature, humidity, landslide_prediction)
                VALUES (%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s)
            """,
            (soil, vibration_str, ax, ay, az, gx, gy, gz,
             moisture, rain, flood, emergency, temperature, humidity, prediction))

            con.commit()

        print("💾 Data saved to database.\n")

        return jsonify({
            "prediction": prediction,
            "status": "OK"
        })

    except Exception as e:
        print("❌ Error:", e)
        return jsonify({"error": str(e)}), 400


if __name__ == "__main__":
    print("🚀 Flask server ready on port 5000")
    app.run(host="0.0.0.0", port=5000)
