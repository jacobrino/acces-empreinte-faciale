// ===================================================================
// ESP32 + AS608 – VERSION FINALE ULTIME (2025)
// → Enrôlement synchrone + mDNS + JSON + logs + suppression
// → RÉUTILISATION DES ID LIBÉRÉS (comportement professionnel)
// → NOM RÉEL AFFICHÉ + ENVOYÉ AU SERVEUR À CHAQUE ACCÈS
// ===================================================================

#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <Adafruit_Fingerprint.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>

// ====================== WIFI ======================
const char* ssid = "Spray_info_2Gh";
const char* password = "Fand.007aon!!##";

// ====================== SERVEUR FLASK ======================
const String logUrl = "http://192.168.1.252:5000/api/access_log";

// ====================== CAPTEUR ======================
#define FINGERPRINT_RX 16
#define FINGERPRINT_TX 17
HardwareSerial serialFingerprint(2);
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&serialFingerprint);

WebServer server(80);
bool enrolling = false;

// ← NOUVELLE LIGNE : on garde le nom de chaque utilisateur
String userNames[163];  // index 0 inutilisé → userNames[1] = "Tsiresy", etc.

// ====================== ENVOI LOG (avec le vrai nom) ======================
void sendLog(int id, String status, String name = "Inconnu") {
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  http.begin(logUrl);
  http.addHeader("Content-Type", "application/json");
  DynamicJsonDocument doc(256);
  doc["fingerprintId"] = id;
  doc["userName"] = name;
  doc["status"] = status;
  String payload;
  serializeJson(doc, payload);
  http.POST(payload);
  http.end();
}

// ====================== TEST ======================
void handleTest() {
  server.send(200, "text/plain", 
    "ESP32 + AS608 EN LIGNE !\n"
    "http://esp32-biometrie.local\n"
    "Réutilisation des ID activée");
}

// ====================== TROUVER LE PLUS PETIT ID LIBRE ======================
uint16_t getNextAvailableId() {
  for (uint16_t id = 1; id < 162; id++) {
    if (finger.loadModel(id) != FINGERPRINT_OK) {
      return id;
    }
  }
  return 0;
}

// ====================== ENRÔLEMENT SYNCHRONE ======================
void handleEnrollSync() {
  if (enrolling) {
    server.send(409, "application/json", "{\"error\":\"Enrôlement en cours\"}");
    return;
  }

  String body = server.arg("plain");
  if (body.length() == 0) {
    server.send(400, "application/json", "{\"error\":\"Body vide\"}");
    return;
  }

  Serial.println("JSON reçu : " + body);

  DynamicJsonDocument doc(1024);
  DeserializationError error = deserializeJson(doc, body);
  if (error) {
    Serial.println("JSON invalide !");
    server.send(400, "application/json", "{\"error\":\"JSON invalide\"}");
    return;
  }

  String name = doc["full_name"] | "Inconnu";

  Serial.printf("\n[ENROLL SYNC] Demande pour : %s\nPosez le doigt (1/2)...\n", name.c_str());
  enrolling = true;

  uint8_t p;
  while ((p = finger.getImage()) != FINGERPRINT_OK) {
    server.handleClient();
    delay(50);
    if (p == FINGERPRINT_NOFINGER) continue;
    server.send(500, "application/json", "{\"error\":\"Image 1 échouée\"}");
    enrolling = false; return;
  }
  if (finger.image2Tz(1) != FINGERPRINT_OK) { server.send(500, "application/json", "{\"error\":\"Tz1 échoué\"}"); enrolling = false; return; }

  Serial.println("Image 1 OK. Retirez le doigt...");
  delay(2000);
  Serial.println("Posez le même doigt (2/2)...");

  while ((p = finger.getImage()) != FINGERPRINT_OK) {
    server.handleClient();
    delay(50);
    if (p == FINGERPRINT_NOFINGER) continue;
    server.send(500, "application/json", "{\"error\":\"Image 2 échouée\"}");
    enrolling = false; return;
  }
  if (finger.image2Tz(2) != FINGERPRINT_OK) { server.send(500, "application/json", "{\"error\":\"Tz2 échoué\"}"); enrolling = false; return; }
  if (finger.createModel() != FINGERPRINT_OK) { server.send(500, "application/json", "{\"error\":\"Modèle échoué\"}"); enrolling = false; return; }

  uint16_t id = getNextAvailableId();
  if (id == 0) {
    server.send(507, "application/json", "{\"error\":\"Capteur plein (162 max)\"}");
    enrolling = false;
    return;
  }

  if (finger.storeModel(id) != FINGERPRINT_OK) {
    server.send(500, "application/json", "{\"error\":\"Stockage échoué\"}");
    enrolling = false;
    return;
  }

  // ← ON SAUVEGARDE LE NOM LOCALEMENT
  userNames[id] = name;

  Serial.printf("EMPREINTE ENREGISTRÉE → ID #%d | %s (réutilisation activée)\n", id, name.c_str());
  sendLog(id, "enrolled", name);

  DynamicJsonDocument res(512);
  res["fingerprintId"] = id;
  res["fullName"] = name;
  String output;
  serializeJson(res, output);
  server.send(200, "application/json", output);
  enrolling = false;
}

// ====================== SUPPRESSION ======================
void handleDelete() {
  if (!server.hasArg("id")) { 
    server.send(400, "text/plain", "id manquant"); 
    return; 
  }
  uint16_t id = server.arg("id").toInt();
  
  if (finger.deleteModel(id) == FINGERPRINT_OK) {
    userNames[id] = "";  // on efface aussi le nom
    Serial.printf("Empreinte ID #%d supprimée → ID #%d désormais réutilisable !\n", id, id);
    server.send(200, "text/plain", "OK");
  } else {
    server.send(500, "text/plain", "Échec suppression (ID inexistant ?)");
  }
}

// ====================== VÉRIFICATION + NOM RÉEL AFFICHE + ENVOYÉ ======================
void checkFingerprint() {
  if (enrolling) return;
  if (finger.getImage() != FINGERPRINT_OK) return;
  if (finger.image2Tz() != FINGERPRINT_OK) return;
  
  if (finger.fingerFastSearch() != FINGERPRINT_OK) {
    Serial.println("ACCÈS REFUSÉ");
    sendLog(0, "denied");  // refusé → ID 0
    return;
  }

  uint16_t id = finger.fingerID;
  String name = userNames[id];
  if (name.length() == 0) name = "Inconnu";

  Serial.printf("ACCÈS AUTORISÉ → %s (ID #%d)\n", name.c_str(), id);
  sendLog(id, "authorized", name);  // on envoie le vrai nom au serveur
}

// ====================== SETUP & LOOP ======================
void setup() {
  Serial.begin(115200);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\nWiFi connecté ! IP: " + WiFi.localIP().toString());

  serialFingerprint.begin(57600, SERIAL_8N1, FINGERPRINT_RX, FINGERPRINT_TX);
  if (!finger.verifyPassword()) { 
    Serial.println("Capteur non détecté !"); 
    while (1); 
  }
  finger.getTemplateCount();
  Serial.printf("Capteur AS608 OK – %d empreintes enregistrées\n", finger.templateCount);

  if (MDNS.begin("esp32-biometrie")) {
    Serial.println("mDNS activé → http://esp32-biometrie.local");
  }

  server.on("/test", HTTP_GET, handleTest);
  server.on("/api/enroll_sync", HTTP_POST, handleEnrollSync);
  server.on("/api/delete_fingerprint", HTTP_DELETE, handleDelete);
  server.begin();
  Serial.println("Serveur démarré – Réutilisation des ID activée");
}

void loop() {
  server.handleClient();
  checkFingerprint();
  delay(50);
}