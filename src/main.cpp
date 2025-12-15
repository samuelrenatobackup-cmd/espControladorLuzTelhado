#include <WiFi.h>
#include "internet.h"
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include <Adafruit_NeoPixel.h>
#include <ezTime.h>

#define LED_PIN 19
#define NUM_LEDS 24 

Adafruit_NeoPixel fita = Adafruit_NeoPixel(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

void apagarFita() {
  for (int i = 0; i < NUM_LEDS; i++) {
    fita.setPixelColor(i, 0);
  }
  fita.show();
}

void acenderFita(int r, int g, int b) {
  for (int i = 0; i < NUM_LEDS; i++) {
    fita.setPixelColor(i, fita.Color(r, g, b));
  }
  fita.show();
}

int pinoLuz = 34;

const int SERVO_PIN = 18;
Servo servoTelhado;

const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;

const char* topic_luz = "niwa/SensorLuz";
const char* topic_telhado = "niwa/ControladorTelhado";

WiFiClient espClient;
PubSubClient client(espClient);

Timezone br;

unsigned long intervalo = 60000;   
unsigned long ultimoEnvio = 0;

int ultimoMinuto = -1; 

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (int i = 0; i < length; i++) msg += (char)payload[i];

  Serial.print("[MQTT] Recebido no telhado: ");
  Serial.println(msg);

  if (String(topic) == topic_telhado) {
    if (msg == "ABRIR") servoTelhado.write(0);
    if (msg == "FECHAR") servoTelhado.write(180);
  }
}

void reconnect() {
  while (!client.connected()) {
    if (client.connect("ESP32_Luz")) {
      client.subscribe(topic_telhado);
    } else {
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(pinoLuz, INPUT);

  servoTelhado.attach(SERVO_PIN);
  servoTelhado.write(180);

  fita.begin();
  fita.show();
  fita.setBrightness(50);

  conectaWiFi();

  waitForSync();
  br.setLocation("America/Sao_Paulo");

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(mqttCallback);
}

void loop() {
  if (!client.connected()) reconnect();
  client.loop();
  events();

  int hora = br.hour();
  int minuto = br.minute();

 
  if (minuto != ultimoMinuto) {
    ultimoMinuto = minuto;

    Serial.print("[TEMPO] Agora são: ");
    Serial.print(hora);
    Serial.print(":");
    if (minuto < 10) Serial.print("0");
    Serial.println(minuto);
  }

  if (hora >= 18 && hora <= 23) {
    acenderFita(255, 255, 255);
  } else {
    apagarFita();
  }

  unsigned long agora = millis();

  if (agora - ultimoEnvio >= intervalo) {
    ultimoEnvio = agora;

    int leitura = analogRead(pinoLuz);
    int luz = map(leitura, 0, 4095, 100, 0);

    Serial.print("[SENSOR] Bruto: ");
    Serial.print(leitura);
    Serial.print(" | Luz: ");
    Serial.print(luz);
    Serial.println("%");

    JsonDocument doc;
    doc["Luz"] = luz;

    String jsonString;
    serializeJson(doc, jsonString);
    client.publish(topic_luz, jsonString.c_str());

    Serial.print("[MQTT] Enviado -> ");
    Serial.println(jsonString);
    Serial.println("------------------------------------------");
  }
}
