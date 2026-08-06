#include <Wire.h>
#include <Adafruit_BMP280.h>
#include <DHT.h>
#include "weather_model.h"

//================ DHT11 =================//
#define DHTPIN 2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

//================ Rain Sensor ================//
#define RAIN_AO A0
#define RAIN_DO 3

//================ MQ135 Air Quality =================//
#define MQ135_AO A1

//================ BMP280 Pressure =================//
Adafruit_BMP280 bmp;
bool bmpConnected = false;

float previousPressure = 0.0;
bool firstRun = true;
unsigned long lastUpdate = 0;

void setup()
{
  Serial.begin(9600);
  dht.begin();

  pinMode(RAIN_DO, INPUT);
  Wire.setWireTimeout(30000, true);

  if (bmp.begin(0x76) || bmp.begin(0x77)) {
    bmpConnected = true;
  }

  Serial.println("==============================================");
  Serial.println(" TINYML SMART ENVIRONMENT MONITORING SYSTEM");
  Serial.println("==============================================");
}

void loop()
{
  // Non-blocking loop update every 3 seconds
  if (millis() - lastUpdate < 3000) return;
  lastUpdate = millis();

  // 1. Read DHT11
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  // 2. Read BMP280 Pressure
  float pressure = 1013.25;
  if (bmpConnected) {
    float readP = bmp.readPressure() / 100.0;
    if (readP > 800 && readP < 1100) pressure = readP;
  }

  // 3. Read Rain Sensor
  int rainAnalog = analogRead(RAIN_AO);
  int rainDigital = digitalRead(RAIN_DO);

  // 4. Read Air Quality (MQ135)
  int mqAnalog = analogRead(MQ135_AO);

  // Handle DHT Error
  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("\n[ERROR] Failed to read from DHT11 sensor!");
    return;
  }

  // Calculate Barometric Pressure Drop Trend
  if (firstRun) {
    previousPressure = pressure;
    firstRun = false;
  }
  float pressureChange = pressure - previousPressure;

  // Print Clean Sensor Readings
  Serial.println("\n----------------------------------------------");
  Serial.print("Temperature        : "); Serial.print(temperature); Serial.println(" °C");
  Serial.print("Humidity           : "); Serial.print(humidity); Serial.println(" %");
  Serial.print("Pressure           : "); Serial.print(pressure); 
  Serial.print(" hPa (Trend: "); Serial.print(pressureChange, 2); Serial.println(" hPa)");
  
  Serial.print("Air Quality (MQ135): "); Serial.print(mqAnalog);
  if (mqAnalog <= 300) Serial.println(" (Good)");
  else if (mqAnalog <= 600) Serial.println(" (Moderate)");
  else Serial.println(" (Poor)");

  Serial.print("Rain Sensor Raw    : "); Serial.print(rainAnalog);
  if (rainDigital == LOW || rainAnalog < 500) {
    Serial.println(" (WATER DETECTED 🌧️)");
  } else {
    Serial.println(" (DRY ☀️)");
  }

  //================ TinyML Inference & Sensor Fusion =================//
  int prediction = predict_weather(temperature, humidity, pressure, pressureChange);

  Serial.println("\n========== TINYML FORECAST RESULT ==========");
  Serial.print("Model Class Output : "); Serial.println(prediction);
  Serial.print("Forecast Status    : ");

  // Direct Hardware Override if water is physically present on rain sensor
  if (rainDigital == LOW || rainAnalog < 500) {
    if (prediction >= 2 || pressureChange < -1.0) {
      Serial.println("⚡ HEAVY RAINSTORM IN PROGRESS!");
      Serial.println("Recommendation     : High surface moisture & dropping pressure. Stay indoors!");
    } else {
      Serial.println("🌧️ RAIN DETECTED NOW!");
      Serial.println("Recommendation     : Physical rain detected on plate. Keep an umbrella handy.");
    }
  } 
  // Machine Learning Atmospheric Forecast when rain sensor is dry
  else {
    if (prediction == 3) {
      Serial.println("⚡ SEVERE THUNDERSTORM WARNING (Approaching)");
      Serial.println("Recommendation     : Rapid barometric pressure drop detected! Severe weather incoming.");
    } else if (prediction == 2) {
      Serial.println("🌩️ RAINSTORM EXPECTED SOON");
      Serial.println("Recommendation     : High humidity and falling pressure. Expect heavy rain.");
    } else if (prediction == 1) {
      Serial.println("🌧️ LIGHT / MODERATE RAIN CHANCE");
      Serial.println("Recommendation     : Unsettled atmospheric conditions.");
    } else {
      Serial.println("☀️ CLEAR / SUNNY");
      Serial.println("Recommendation     : Stable atmospheric conditions.");
    }
  }
  Serial.println("----------------------------------------------");
}