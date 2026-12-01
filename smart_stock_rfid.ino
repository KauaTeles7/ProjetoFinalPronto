/*
  Smart Stock - Leitor RFID (ESP8266 NodeMCU + RC522)

  Envia pela serial (115200 baud) as linhas que o server.js espera:
    SMARTSTOCK|READY           -> leitor inicializado e pronto
    SMARTSTOCK|RFID|04A1B2C3   -> UID da tag lida (hexadecimal, sem espacos)
    SMARTSTOCK|ERROR|mensagem  -> problema de fiacao / leitor

  Biblioteca necessaria (Gerenciador de Bibliotecas):
    "MFRC522" por GithubCommunity (miguelbalboa)

  Placa: NodeMCU 1.0 (ESP-12E Module)  |  Velocidade do monitor serial: 115200
*/

#include <SPI.h>
#include <MFRC522.h>

// ---------- PINOS (ajuste aqui se sua fiacao for diferente) ----------
#define SS_PIN   D2   // RC522 SDA  (GPIO4)
#define RST_PIN  D1   // RC522 RST  (GPIO5)
// SCK = D5 (GPIO14) | MISO = D6 (GPIO12) | MOSI = D7 (GPIO13) -> pinos SPI fixos

// LED da placa (no NodeMCU o LED acende com nivel BAIXO)
#define LED_PIN        LED_BUILTIN
#define LED_ACENDE     LOW
#define LED_APAGA      HIGH

#define BAUD_RATE              115200
#define INTERVALO_TENTATIVA_MS 3000   // tempo entre tentativas de iniciar o RC522
#define INTERVALO_SAUDE_MS     2000   // tempo entre verificacoes de que o RC522 segue respondendo

MFRC522 leitor(SS_PIN, RST_PIN);

bool leitorPronto = false;
unsigned long ultimaTentativa = 0;
unsigned long ultimaSaude = 0;

// O RC522 desconectado/mal ligado devolve 0x00 ou 0xFF no registrador de versao.
bool rc522Responde() {
  byte versao = leitor.PCD_ReadRegister(MFRC522::VersionReg);
  return versao != 0x00 && versao != 0xFF;
}

bool iniciarLeitor() {
  leitor.PCD_Init();
  delay(50);

  if (!rc522Responde()) {
    Serial.println(F("SMARTSTOCK|ERROR|RC522 nao responde. Confira a fiacao e a alimentacao de 3.3V"));
    return false;
  }

  Serial.println(F("SMARTSTOCK|READY"));
  return true;
}

void piscarLed() {
  digitalWrite(LED_PIN, LED_ACENDE);
  delay(80);
  digitalWrite(LED_PIN, LED_APAGA);
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LED_APAGA);

  Serial.begin(BAUD_RATE);
  delay(100);
  Serial.println();   // fecha qualquer lixo do boot para a proxima linha chegar limpa

  SPI.begin();
  leitorPronto = iniciarLeitor();
  ultimaTentativa = millis();
}

void loop() {
  unsigned long agora = millis();

  // Leitor ainda nao iniciou (ou foi perdido): tenta de novo de tempos em tempos.
  if (!leitorPronto) {
    if (agora - ultimaTentativa >= INTERVALO_TENTATIVA_MS) {
      ultimaTentativa = agora;
      leitorPronto = iniciarLeitor();
    }
    delay(10);
    return;
  }

  // Confere periodicamente se o RC522 continua respondendo (fio solto, etc.).
  if (agora - ultimaSaude >= INTERVALO_SAUDE_MS) {
    ultimaSaude = agora;
    if (!rc522Responde()) {
      leitorPronto = false;
      ultimaTentativa = agora;
      Serial.println(F("SMARTSTOCK|ERROR|RC522 parou de responder. Confira a fiacao"));
      return;
    }
  }

  // Aguarda uma tag nova perto da antena.
  if (!leitor.PICC_IsNewCardPresent()) {
    delay(20);
    return;
  }
  if (!leitor.PICC_ReadCardSerial()) {
    return;
  }

  // Monta o UID em hexadecimal maiusculo (ex.: 04A1B2C3 ou 04A1B2C3D4E5F6).
  String uid = "";
  for (byte i = 0; i < leitor.uid.size; i++) {
    if (leitor.uid.uidByte[i] < 0x10) uid += '0';
    uid += String(leitor.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();

  Serial.print(F("SMARTSTOCK|RFID|"));
  Serial.println(uid);

  piscarLed();

  // Encerra a comunicacao com a tag para nao ler a mesma varias vezes seguidas.
  leitor.PICC_HaltA();
  leitor.PCD_StopCrypto1();
  delay(300);
}
