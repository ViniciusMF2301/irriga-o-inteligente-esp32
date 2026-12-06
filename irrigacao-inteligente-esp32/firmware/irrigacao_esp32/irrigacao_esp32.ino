/*
  Controle Inteligente de Irrigação - ESP32 + MQTT
  Aluno: Vinicius Menezes Felix

  Bibliotecas: PubSubClient (Nick O'Leary) - instalar pelo Gerenciador de Bibliotecas
  Placa: "ESP32 Dev Module"

  Tópicos MQTT:
    vinicius/irrigacao/umidade   -> ESP32 publica a umidade (0-100 %)
    vinicius/irrigacao/estado    -> ESP32 publica o estado da bomba e o modo
    vinicius/irrigacao/comando   -> ESP32 recebe: LIGAR | DESLIGAR | AUTO
*/

#include <WiFi.h>
#include <PubSubClient.h>

// ===== CONFIGURAR =====
const char* WIFI_SSID = "NOME_DA_SUA_REDE";
const char* WIFI_PASS = "SENHA_DA_SUA_REDE";
const char* MQTT_SERVER = "broker.hivemq.com";   // broker público
const int   MQTT_PORT = 1883;

const char* TOPICO_UMIDADE = "vinicius/irrigacao/umidade";
const char* TOPICO_ESTADO  = "vinicius/irrigacao/estado";
const char* TOPICO_COMANDO = "vinicius/irrigacao/comando";

const int PIN_SENSOR = 34;   // saída analógica (AO) do YL-69
const int PIN_BOMBA  = 26;   // vai para a base do transistor (ou IN do módulo relé)

// Calibração: leia o valor bruto no monitor serial com o sensor no ar (seco)
// e dentro de um copo com água (molhado) e ajuste aqui.
int VALOR_SECO    = 4095;
int VALOR_MOLHADO = 1100;

// Limites do modo automático (histerese, evita ligar/desligar toda hora)
const int LIGAR_ABAIXO_DE    = 30;  // % -> liga a bomba
const int DESLIGAR_ACIMA_DE  = 45;  // % -> desliga a bomba

const unsigned long INTERVALO_LEITURA = 2000;  // ms
// ======================

WiFiClient espClient;
PubSubClient client(espClient);

bool modoAuto = true;
bool bombaLigada = false;
int umidade = 0;
unsigned long ultimaLeitura = 0;

void setBomba(bool ligar) {
  bombaLigada = ligar;
  digitalWrite(PIN_BOMBA, ligar ? HIGH : LOW);
  Serial.print("[BOMBA] ");
  Serial.println(ligar ? "LIGADA" : "DESLIGADA");
  publicarEstado();
}

void publicarEstado() {
  String msg = String("Bomba: ") + (bombaLigada ? "LIGADA" : "DESLIGADA") +
               " | Modo: " + (modoAuto ? "AUTO" : "MANUAL");
  client.publish(TOPICO_ESTADO, msg.c_str(), true);
}

void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  msg.toUpperCase();
  Serial.print("[MQTT] Comando recebido: ");
  Serial.println(msg);

  if (msg == "LIGAR") {
    modoAuto = false;
    setBomba(true);
  } else if (msg == "DESLIGAR") {
    modoAuto = false;
    setBomba(false);
  } else if (msg == "AUTO") {
    modoAuto = true;
    publicarEstado();
  }
}

void conectarWiFi() {
  Serial.print("[WIFI] Conectando em ");
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.print("\n[WIFI] Conectado. IP: ");
  Serial.println(WiFi.localIP());
}

void conectarMQTT() {
  while (!client.connected()) {
    Serial.print("[MQTT] Conectando ao broker...");
    String clientId = "esp32-irrigacao-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println(" conectado!");
      client.subscribe(TOPICO_COMANDO);
      publicarEstado();
    } else {
      Serial.print(" falhou (rc=");
      Serial.print(client.state());
      Serial.println("). Nova tentativa em 3s");
      delay(3000);
    }
  }
}

int lerUmidade() {
  int bruto = analogRead(PIN_SENSOR);
  int pct = map(bruto, VALOR_SECO, VALOR_MOLHADO, 0, 100);
  pct = constrain(pct, 0, 100);
  Serial.print("[SENSOR] Valor bruto: ");
  Serial.print(bruto);
  Serial.print(" -> Umidade: ");
  Serial.print(pct);
  Serial.println(" %");
  return pct;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOMBA, OUTPUT);
  digitalWrite(PIN_BOMBA, LOW);
  conectarWiFi();
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(callback);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) conectarWiFi();
  if (!client.connected()) conectarMQTT();
  client.loop();

  unsigned long agora = millis();
  if (agora - ultimaLeitura >= INTERVALO_LEITURA) {
    ultimaLeitura = agora;
    umidade = lerUmidade();
    client.publish(TOPICO_UMIDADE, String(umidade).c_str());

    if (modoAuto) {
      if (umidade < LIGAR_ABAIXO_DE && !bombaLigada) {
        Serial.println("[AUTO] Solo seco -> ligando bomba");
        setBomba(true);
      } else if (umidade > DESLIGAR_ACIMA_DE && bombaLigada) {
        Serial.println("[AUTO] Solo úmido -> desligando bomba");
        setBomba(false);
      }
    }
  }
}
