// RFCProtocol.h
// Gemeinsames Funkformat von V3 und V4. Beide Kopien müssen identisch bleiben.
// Hier stehen Pakettypen, Byte-Kodierung, Routenprüfung und Duplikat-Hilfen.
// session + id identifizieren die ursprüngliche Nachricht; attempt unterscheidet Wiederholungen.

#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace rfc {
  constexpr size_t MAX_TEXT = 105;
  constexpr size_t MAX_SN_FRAME = MAX_TEXT + 7; // QoS-1 PUBLISH header
  constexpr size_t MAX_NODE_NAME = 21;
  constexpr uint8_t JOIN_SUPPORTS_NAME = 1;
  constexpr uint8_t MAX_ROUTE = 8;
  constexpr uint8_t MAX_REGISTRATION_RELAYS = MAX_ROUTE - 2;
  constexpr uint32_t REGISTRATION_ROUTE_MS = 60000;
  // source + up to 6 relays + destination
  constexpr size_t HEADER = 18 + MAX_ROUTE;
  constexpr uint32_t MESH_TIMEOUT_MS = 360000;
  constexpr size_t TIME_TRAILER = 8;
  constexpr size_t MAX_FRAME = HEADER + MAX_TEXT + TIME_TRAILER;
  constexpr uint8_t DATA = 1, ACK = 2, JOIN = 3,
  ASSIGN = 4, CONFIRM = 5, BROADCAST = 6, READ = 7, READ_OK = 8,
  NEIGHBOR_BEACON = 9, NEIGHBOR_REPORT = 10, NAME_UPDATE = 11, RADIO_PING = 12, RADIO_PONG = 13,
  POWER_SET = 14, POWER_RESULT = 15, MQTT_SN = 16;
  constexpr uint8_t MAX_TX_DBM = 10;
  constexpr uint8_t POWER_FAILED = 255;
  constexpr uint32_t NAME_UPDATE_MS = 60000;

  // Sample: sender ID, RSSI + 200, SNR in quarter-dB + 128, age in seconds.
  constexpr uint8_t NEIGHBOR_SAMPLE_SIZE = 4;
  constexpr uint8_t NEIGHBOR_MAX_AGE_S = 240;
  constexpr uint8_t NEIGHBOR_BATCH = 12;
  constexpr uint32_t NEIGHBOR_RELAY_MS = 12000;
  constexpr uint8_t GATEWAY_UNKNOWN = 255;
  constexpr uint8_t GATEWAY_ADVERT_SIZE = 4;
  constexpr uint16_t GATEWAY_MAX_AGE_S = 600;

  inline bool fieldNode(uint8_t id) { return id >= 3 && id <= 254; }
  inline bool radioNode(uint8_t id) { return id == 1 || fieldNode(id); }

  constexpr uint32_t ACK_JITTER_MS = 8000;
  // route enthält beim DATA-Paket die bisherigen Sender, beim ACK/READ/READ_OK
  // den vollständigen Hinweg inklusive Ziel. cursor ist der Index des nächsten
  // Empfängers auf dieser Route. attempt gehört zur Übertragung, nicht zur Nachrichten-ID.
  struct Packet {
    uint8_t type = 0, source = 0, destination = 0;
    uint32_t session = 0, id = 0;
    uint32_t sentUtc = 0, txUtc = 0;
    uint8_t routeLength = 0, cursor = 0, attempt = 0;
    uint8_t route[MAX_ROUTE] = {};
    uint8_t length = 0;
    uint8_t payload[MAX_SN_FRAME] = {};
  };
  // Schreibt einen 32-Bit-Wert byteweise (Little Endian); unabhängig vom Speicherlayout des Controllers.
  inline void put32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
  }
  // Liest einen zuvor mit put32 geschriebenen 32-Bit-Wert.
  inline uint32_t get32(const uint8_t* p) {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8 * i);
    return v;
  }
  // Prüft Länge, erlaubte IDs, Schleifenfreiheit und den zum Pakettyp passenden Routen-Cursor.
  inline bool routeValid(const Packet& p) {
    if (p.routeLength > MAX_ROUTE) return false;
    for (uint8_t i=0; i<p.routeLength; ++i) {
      if (p.route[i]!=1 && (p.route[i]<3 || p.route[i]>254)) return false;
      for (uint8_t j=0; j<i; ++j) if(p.route[i]==p.route[j]) return false;
    }
    if (p.type == MQTT_SN || p.type == DATA || p.type == NAME_UPDATE || p.type == RADIO_PING || p.type == POWER_SET) {
      if (!p.routeLength || p.routeLength>=MAX_ROUTE || p.route[0]!=p.source || p.cursor) return false;
      for(uint8_t i=0;i<p.routeLength;++i) if(p.route[i]==p.destination) return false;
    } else if(p.type==ACK || p.type==READ || p.type==RADIO_PONG || p.type==POWER_RESULT) {
      if(p.routeLength<2 || p.route[0]!=p.destination ||
      p.route[p.routeLength-1]!=p.source || p.cursor>=p.routeLength-1) return false;
    } else if (p.type == READ_OK) {
      // READ_OK läuft vom Pi wieder zum Leser: Cursor zeigt auf den nächsten Empfänger.
      if (p.routeLength < 2 || p.route[0] != p.source ||
      p.route[p.routeLength - 1] != p.destination ||
      p.cursor == 0 || p.cursor >= p.routeLength) return false;
    } else if (p.type == NEIGHBOR_REPORT) {
      if (!p.routeLength || p.routeLength >= MAX_ROUTE ||
          p.route[0] != p.source || p.cursor) return false;
      for (uint8_t i = 0; i < p.routeLength; ++i)
        if (!fieldNode(p.route[i])) return false;
    } else if (p.type == JOIN || p.type == ASSIGN || p.type == CONFIRM) {
      // Nur Zwischenknoten stehen in der Route, von der neuen Node zur Bridge.
      // JOIN sammelt sie. ASSIGN zählt rückwärts, CONFIRM vorwärts.
      if (p.routeLength > MAX_REGISTRATION_RELAYS || p.cursor > p.routeLength ||
          (p.type == JOIN && p.cursor)) return false;
      for (uint8_t i = 0; i < p.routeLength; ++i)
        if (!fieldNode(p.route[i]) || p.route[i] == p.source ||
            (p.type == ASSIGN && p.route[i] == p.payload[6])) return false;
    } else if(p.routeLength || p.cursor) return false;
    return true;
  }
  // Initialisiert den Hinweg einer neuen DATA-Nachricht mit der ID ihres Senders.
  inline void startRoute(Packet& p) {
    p.routeLength=1;
    p.route[0]=p.source;
    p.cursor=0;
  }
  // Prüft Pakettyp, Adressen und Nutzdaten, bevor ein Paket gesendet oder verarbeitet werden darf.
  inline bool valid(const Packet& p) {
    if (!routeValid(p)) return false;
    if (!p.session || !p.id) return false;
    if (p.type == MQTT_SN)
      return ((p.source == 1 && fieldNode(p.destination)) ||
              (p.destination == 1 && fieldNode(p.source))) &&
             p.length >= 2 && p.length <= MAX_SN_FRAME && p.payload[0] == p.length;
    if (p.type == JOIN) return p.source == 0 && p.destination == 1 && p.length == 7 && p.payload[6] <= 1;
    if (p.type == ASSIGN) {
      if (p.source != 1 || p.destination != 255 || p.length < 7 ||
          p.length > 7 + MAX_NODE_NAME || !fieldNode(p.payload[6])) return false;
      // Sieben Bytes bleiben das alte Format. Ein einzelnes Nullbyte setzt den Namen zurück.
      if (p.length == 8 && p.payload[7] == 0) return true;
      for (size_t i = 7; i < p.length; ++i)
        if (p.payload[i] < 32 || p.payload[i] > 126) return false;
      return true;
    }
    if (p.type == CONFIRM) return p.source >= 3 && p.source <= 254 && p.destination == 1 && p.length == 6;
    if (p.type == NEIGHBOR_BEACON) {
      if (!radioNode(p.source) || p.destination != 255 || p.attempt) return false;
      if (!p.length) return true;  // Legacy beacon with no distance.
      if (p.length != GATEWAY_ADVERT_SIZE) return false;
      const uint8_t distance = p.payload[0], nextHop = p.payload[1];
      const uint16_t age = p.payload[2] | (uint16_t(p.payload[3]) << 8);
      if (p.source == 1) return distance == 0 && nextHop == 0 && age == 0;
      if (distance == GATEWAY_UNKNOWN) return nextHop == 0 && age == 0;
      return distance > 0 && distance < MAX_ROUTE && radioNode(nextHop) &&
             nextHop != p.source && (distance == 1) == (nextHop == 1) &&
             age > 0 && age < GATEWAY_MAX_AGE_S;
    }
    if (p.type == NEIGHBOR_REPORT) {
      if (!fieldNode(p.source) || p.destination != 1 || p.attempt || !p.length ||
          p.length > NEIGHBOR_BATCH * NEIGHBOR_SAMPLE_SIZE ||
          p.length % NEIGHBOR_SAMPLE_SIZE) return false;
      bool seenSender[255] = {};
      for (uint8_t i = 0; i < p.length; i += NEIGHBOR_SAMPLE_SIZE) {
        const uint8_t sender = p.payload[i];
        if (!radioNode(sender) || sender == p.source || seenSender[sender] ||
            p.payload[i + 1] > 200 || p.payload[i + 3] > NEIGHBOR_MAX_AGE_S) return false;
        seenSender[sender] = true;
      }
      return true;
    }
    if (p.type == BROADCAST) {
      if (p.source != 1 || p.destination != 255 ||
      !p.length || p.length > MAX_TEXT) {
        return false;
      }

      for (size_t i = 0; i < p.length; ++i) {
        if (p.payload[i] < 32 || p.payload[i] > 126) {
          return false;
        }
      }

      return true;
    }
    if (!p.source || p.source == 255 || !p.destination || p.destination == 255) return false;
    // READ trägt die Wartezeit zwischen Empfang und Tastendruck (4 Byte).
    // READ_OK enthält keine Nutzdaten: erst nach erfolgreichem DB-Schreiben senden.
    if (p.type == READ) return p.source >= 3 && p.source <= 254 &&
    p.destination == 1 && p.length == 4 && p.attempt > 0;
    if (p.type == READ_OK) return p.source == 1 && p.destination >= 3 &&
    p.destination <= 254 && p.length == 0 && p.attempt > 0;
    if (p.type == POWER_SET || p.type == POWER_RESULT) {
      if (p.length != 1 || p.attempt) return false;
      if (p.type == POWER_SET)
        return p.source == 1 && fieldNode(p.destination) && p.payload[0] <= MAX_TX_DBM;
      return fieldNode(p.source) && p.destination == 1 &&
             (p.payload[0] <= MAX_TX_DBM || p.payload[0] == POWER_FAILED);
    }
    if (p.type == RADIO_PING || p.type == RADIO_PONG) {
      if (p.length || p.attempt) return false;
      return p.type == RADIO_PING ? p.source == 1 && fieldNode(p.destination)
                                  : fieldNode(p.source) && p.destination == 1;
    }
    if (p.type == ACK) return p.length == 1 && p.payload[0] <= 1;
    if (p.type == NAME_UPDATE) {
      if (p.source != 1 || !fieldNode(p.destination) || p.attempt ||
          p.length > MAX_NODE_NAME) return false;
    } else if (p.type != DATA || !p.length || p.length > MAX_TEXT) return false;
    for (size_t i = 0; i < p.length; ++i)
    if (p.payload[i] < 32 || p.payload[i] > 126) return false;
    return true;
  }
  // Schreibt nur gültige Pakete in den Funkpuffer. Rückgabe 0 bedeutet: nicht senden.
  inline size_t encode(const Packet& p, uint8_t* out) {
    if (!valid(p)) return 0;
    out[0] = 'R';
    out[1] = 'F';
    out[2] = 2;
    out[3] = p.type;
    out[4] = p.source;
    out[5] = p.destination;
    put32(out + 6, p.session);
    put32(out + 10, p.id);
    out[14] = p.length;
    out[15]=p.routeLength;
    out[16]=p.cursor;
    out[17]=p.attempt;
    memcpy(out+18,p.route,MAX_ROUTE);
    memcpy(out + HEADER, p.payload, p.length);
    const size_t length = HEADER + p.length;
    if (p.source != 1 || (p.type != DATA && p.type != BROADCAST) ||
        !p.sentUtc || p.txUtc < p.sentUtc) return length;
    put32(out + length, p.sentUtc);
    put32(out + length + 4, p.txUtc);
    return length + TIME_TRAILER;
  }
  // Prüft zuerst die Pufferlänge, übernimmt dann die Felder und validiert das komplette Paket.
  inline bool decode(const uint8_t* in, size_t n, Packet& p) {
    if (n < HEADER || n > MAX_FRAME || in[0] != 'R' || in[1] != 'F' || in[2] != 2)
    return false;
    const size_t length = HEADER + in[14];
    const bool timed = n == length + TIME_TRAILER;
    if (in[14] > (in[3] == MQTT_SN ? MAX_SN_FRAME : MAX_TEXT) || (n != length && !timed)) return false;
    if (timed && (in[4] != 1 || (in[3] != DATA && in[3] != BROADCAST))) return false;
    p = Packet{};
    p.routeLength=in[15];
    p.cursor=in[16];
    p.attempt=in[17];
    memcpy(p.route,in+18,MAX_ROUTE);
    p.type = in[3];
    p.source = in[4];
    p.destination = in[5];
    p.session = get32(in + 6);
    p.id = get32(in + 10);
    p.length = in[14];
    memcpy(p.payload, in + HEADER, p.length);
    if (timed) {
      p.sentUtc = get32(in + length);
      p.txUtc = get32(in + length + 4);
      if (!p.sentUtc || p.txUtc < p.sentUtc) return false;
    }
    return valid(p);
  }
  // Liest eine Dezimalzahl mit Überlaufprüfung und erwartet danach genau das angegebene Trennzeichen.
  inline bool number(const char*& s, uint32_t& out, char delimiter) {
    out = 0;
    if (*s < '0' || *s > '9') return false;
    while (*s >= '0' && *s <= '9') {
      uint32_t digit = (uint32_t)(*s++ - '0');
      if (out > (UINT32_MAX - digit) / 10) return false;
      out = out * 10 + digit;
    }
    if (*s != delimiter) return false;
    ++s;
    return true;
  }
  // Signed subtraction keeps short deadlines valid across millis() rollover.
  // Vergleicht kurze Zeitfristen auch dann korrekt, wenn millis() seinen 32-Bit-Zähler überläuft.
  inline bool due(uint32_t now, uint32_t deadline) {
    return (int32_t)(now - deadline) >= 0;
  }
  // Kleiner Ringpuffer gegen mehrfach angezeigte Nachrichten; nur RAM, kein Flash-Schreiben.
  struct Seen {
    struct Entry {
      uint32_t session = 0, id = 0;
      uint8_t source = 0;
    };
    Entry entries[16];
    uint8_t next = 0;
    bool contains(uint8_t source, uint32_t session, uint32_t id) const {
      for (const auto& e : entries)
      if (e.source == source && e.session == session && e.id == id) return true;
      return false;
    }
    void add(uint8_t source, uint32_t session, uint32_t id) {
      entries[next].session=session;
      entries[next].id=id;
      entries[next].source=source;
      next = (next + 1) % 16;
    }
  };
}
namespace rfc {
  // Wandelt sechs Geräte-UID-Bytes in zwölf Hexadezimalzeichen plus Nullabschluss um.
  inline void uidText(const uint8_t* uid, char* out) {
    const char* hex = "0123456789ABCDEF";
    for (int i=0;i<6;++i) {
      out[2*i]=hex[uid[i]>>4];
      out[2*i+1]=hex[uid[i]&15];
    }
    out[12]=0;
  }
  // Liest zwölf Hexadezimalzeichen und den folgenden Doppelpunkt aus einem USB-Kommando.
  inline bool parseUid(const char*& text, uint8_t* uid) {
    for(int i=0;i<6;++i) {
      uint8_t v=0;
      for(int j=0;j<2;++j) {
        char c=*text;
        if(!c) return false;
        ++text;
        int d = c>='0' && c<='9' ? c-'0' : c>='A' && c<='F' ? c-'A'+10 : -1;
        if(d<0) return false;
        v=(v<<4)|d;
      }
      uid[i]=v;
    }
    if(*text!=':') return false;
    ++text;
    return true;
  }
}
