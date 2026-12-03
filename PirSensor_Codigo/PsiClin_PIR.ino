/*
 * PsiClin - ESP32 classico com sensor PIR HC-SR501.
 * OUT do sensor em GPIO 27; HIGH indica movimento.
 * O sensor nao confirma ocupacao continua ou direcao de passagem.
 */
#include <WiFi.h>
#include <PubSubClient.h>

// Configure a rede, o broker e a sala antes de gravar no ESP32.
const char* WIFI_SSID = "NOME_DA_REDE";
const char* WIFI_PASSWORD = "SENHA_DO_WIFI";
const char* MQTT_HOST = "192.168.1.100"; // IPv4 ou hostname do broker, sem mqtt://
const uint16_t MQTT_PORT = 1883;
const char* MQTT_USER = "";     // Deixe vazio apenas se o broker permitir acesso anonimo.
const char* MQTT_PASSWORD = "";
const char* SALA_DESTINO = "855"; // Substitua 12 pelo ID da sala.
const char* TOPICO_PRESENCA = "psiclin/salas/" SALA_DESTINO "/presenca"; // Substitua 12 pelo ID da sala.

const uint8_t PINO_PIR = 27;
const uint32_t ESTABILIZACAO_MS = 60000;
const uint32_t FILTRO_MS = 300;
const uint32_t RETENTATIVA_MS = 5000;
const uint32_t HEARTBEAT_MS = 15000;

WiFiClient rede;
PubSubClient mqtt(rede);
String clientId;

uint32_t iniciouEm;
uint32_t mudouEm;
uint32_t ultimaTentativaWiFi;
uint32_t ultimaTentativaMqtt;
uint32_t ultimaTentativaPublicacao;
uint32_t ultimaPublicacao;
bool wifiConectado = false;
bool estabilizado = false;
bool leituraBruta = false;
bool sinalAtivo = false;
bool leituraValida = false;
bool publicacaoPendente = false;
bool primeiraTentativaPublicacao = true;

void atualizarSensor(uint32_t agora) {
  if (!estabilizado) {
    if (agora - iniciouEm < ESTABILIZACAO_MS) return;
    estabilizado = true;
    leituraBruta = digitalRead(PINO_PIR) == HIGH;
    mudouEm = agora;
    Serial.println("PIR estabilizado; aguardando leitura valida.");
  }

  bool leitura = digitalRead(PINO_PIR) == HIGH;
  if (leitura != leituraBruta) {
    leituraBruta = leitura;
    mudouEm = agora;
  }
  if ((!leituraValida || sinalAtivo != leituraBruta) && agora - mudouEm >= FILTRO_MS) {
    sinalAtivo = leituraBruta;
    leituraValida = true;
    publicacaoPendente = true;
    primeiraTentativaPublicacao = true;
    Serial.printf("PIR: %d\n", sinalAtivo ? 1 : 0);
  }
}

void iniciarWiFi(uint32_t agora) {
  ultimaTentativaWiFi = agora;
  Serial.println("Conectando ao Wi-Fi...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void manterConexao(uint32_t agora) {
  if (WiFi.status() != WL_CONNECTED) {
    if (wifiConectado) {
      wifiConectado = false;
      rede.stop();
      Serial.println("Wi-Fi desconectado.");
    }
    if (agora - ultimaTentativaWiFi >= RETENTATIVA_MS) iniciarWiFi(agora);
    return;
  }

  if (!wifiConectado) {
    wifiConectado = true;
    Serial.print("IP do ESP32: ");
    Serial.println(WiFi.localIP());
    ultimaTentativaMqtt = agora - RETENTATIVA_MS;
  }
  if (mqtt.connected() || !leituraValida || agora - ultimaTentativaMqtt < RETENTATIVA_MS) return;

  ultimaTentativaMqtt = agora;
  Serial.println("Conectando ao broker MQTT...");
  bool conectado = MQTT_USER[0] == '\0'
      ? mqtt.connect(clientId.c_str())
      : mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD);
  if (conectado) {
    publicacaoPendente = true;
    primeiraTentativaPublicacao = true;
    Serial.println("MQTT conectado.");
  } else {
    Serial.printf("Falha na conexao MQTT: %d\n", mqtt.state());
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PINO_PIR, INPUT);
  iniciouEm = millis();
  Serial.println("Aguardando 60 segundos de estabilizacao do PIR.");

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  clientId = "psiclin-" + WiFi.macAddress();
  clientId.replace(":", "");
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setKeepAlive(15);
  mqtt.setSocketTimeout(3);
  iniciarWiFi(millis());
}

void loop() {
  atualizarSensor(millis());
  manterConexao(millis());

  if (WiFi.status() == WL_CONNECTED && mqtt.connected() && mqtt.loop()) {
    // A conexao pode ter bloqueado; leia o sensor novamente antes de publicar.
    atualizarSensor(millis());
    uint32_t agora = millis();
    bool heartbeat = agora - ultimaPublicacao >= HEARTBEAT_MS;
    bool podeTentar = primeiraTentativaPublicacao ||
        agora - ultimaTentativaPublicacao >= RETENTATIVA_MS;
    if (leituraValida && (publicacaoPendente || heartbeat) && podeTentar) {
      ultimaTentativaPublicacao = agora;
      primeiraTentativaPublicacao = false;
      // PubSubClient publica com QoS 0; o backend exige retain=false.
      if (mqtt.publish(TOPICO_PRESENCA, sinalAtivo ? "1" : "0", false)) {
        publicacaoPendente = false;
        ultimaPublicacao = agora;
        Serial.printf("MQTT: %s -> %d\n", TOPICO_PRESENCA, sinalAtivo ? 1 : 0);
      } else {
        publicacaoPendente = true;
        Serial.println("Falha ao publicar no MQTT; nova tentativa em 5 segundos.");
      }
    }
  }
  delay(20);
}
