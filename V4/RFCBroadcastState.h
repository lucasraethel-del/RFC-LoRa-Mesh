// RFCBroadcastState.h
// Begrenzte Empfängerliste und Fortschritt eines laufenden Broadcasts.
// Bestätigungen werden pro Empfänger zugeordnet, nicht nur pro Nachricht.

#pragma once
#include "RFCProtocol.h"
namespace rfc {
  struct BroadcastState {
    static constexpr uint8_t MAX_NODES = 32, MAX_RETRIES = 2;
    bool active=false, retryWaiting=false;
    uint8_t nodes[MAX_NODES]={}, attempts[MAX_NODES]={};
    bool acknowledged[MAX_NODES]={};
    uint8_t count=0, current=0;
    uint32_t deadline=0;
    Packet packet;
    int index(uint8_t node) const {
      for(uint8_t i=0;i<count;++i) if(nodes[i]==node) return i;
      return -1;
    }
    bool complete() const {
      for(uint8_t i=0;i<count;++i) if(!acknowledged[i]) return false;
      return true;
    }
    bool accept(const Packet& ack) {
      if(!active || ack.type!=ACK || ack.cursor!=0 || ack.destination!=1 || ack.session!=packet.session || ack.id!=packet.id) return false;
      int i=index(ack.source);
      if(i<0 || acknowledged[i]) return false;
      acknowledged[i]=true;
      return true;
    }
    bool parse(const char*& text) {
      count=0;
      while(true) {
        if(count>=MAX_NODES) return false;
        // Parse digits with a checked 32-bit conversion and either separator.
        const char* end=text;
        while(*end>='0' && *end<='9') ++end;
        if(*end!=',' && *end!=':') return false;
        const char delimiter=*end;
        uint32_t n=0;
        if(!number(text,n,delimiter) || n<3 || n>254 || index((uint8_t)n)>=0) return false;
        nodes[count++]=(uint8_t)n;
        if(delimiter==':') return true;
      }
    }
  };
}
