#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

#define DHT_PIN 4
#define DHT_TYPE DHT22
#define LED_ROUGE 2
#define LED_VERTE 5
#define BOUTON 18

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

const char* MQTT_BROKER = "broker.hivemq.com";
const int MQTT_PORT = 1883;
const char* MQTT_TOPIC = "iotmonitor/oumaima-ghailan/temperature";

WiFiClient espClient;
PubSubClient mqtt(espClient);
DHT dht(DHT_PIN, DHT_TYPE);

bool modeTest = false;
bool ancienEtat = HIGH;
unsigned long dernierEnvoi = 0;
unsigned long dernierAppui = 0;

void connecterWiFi() {
  Serial.print("Connexion Wi-Fi");

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWi-Fi connecté");
}

void connecterMQTT() {
  while (!mqtt.connected()) {
    String clientId = "esp32-" + String(random(0, 999999));

    if (mqtt.connect(clientId.c_str())) {
      Serial.println("MQTT connecté");
    } else {
      Serial.println("Erreur connexion MQTT");
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(LED_ROUGE, OUTPUT);
  pinMode(LED_VERTE, OUTPUT);
  pinMode(BOUTON, INPUT_PULLUP);

  dht.begin();

  connecterWiFi();
  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
}

void loop() {

  if (!mqtt.connected()) {
    connecterMQTT();
  }

  mqtt.loop();

  // Gestion du bouton poussoir
  bool etatBouton = digitalRead(BOUTON);

  if (ancienEtat == HIGH && etatBouton == LOW
      && millis() - dernierAppui > 200) {

    modeTest = !modeTest;
    dernierAppui = millis();

    if (modeTest) {
      Serial.println("Mode TEST ALERTE activé");
    } else {
      Serial.println("Mode NORMAL activé");
    }
  }

  ancienEtat = etatBouton;

  // Lecture toutes les 2 secondes
  if (millis() - dernierEnvoi >= 2000) {

    dernierEnvoi = millis();

    float temperature = dht.readTemperature();
    float humidite = dht.readHumidity();

    if (isnan(temperature) || isnan(humidite)) {
      Serial.println("Erreur de lecture DHT22");
      digitalWrite(LED_ROUGE, LOW);
      digitalWrite(LED_VERTE, LOW);
      return;
    }

    // Simulation d'une température élevée
    if (modeTest) {
      temperature = 35.0;
    }

    bool alerte = temperature > 30.0;

    digitalWrite(LED_ROUGE, alerte ? HIGH : LOW);

    digitalWrite(LED_VERTE,
      temperature >= 20.0 && temperature <= 30.0
      ? HIGH : LOW);

    Serial.println("------------------------");

    Serial.print("Température : ");
    Serial.print(temperature);
    Serial.println(" °C");

    Serial.print("Humidité : ");
    Serial.print(humidite);
    Serial.println(" %");

    if (alerte) {
      Serial.println("ALERTE : température élevée !");
    } else if (temperature >= 20.0) {
      Serial.println("Température normale");
    } else {
      Serial.println("Température inférieure à 20 °C");
    }

    // Création du message JSON
    String message = "{\"deviceId\":\"esp32-labo-01\",";
    message += "\"temperature\":" + String(temperature);
    message += ",\"unit\":\"C\",";
    message += "\"alert\":";
    message += alerte ? "true" : "false";
    message += "}";

    // Publication MQTT
    if (mqtt.publish(MQTT_TOPIC, message.c_str())) {
      Serial.print("Publié : ");
      Serial.println(message);
    } else {
      Serial.println("Échec de publication MQTT");
    }
  }
}
