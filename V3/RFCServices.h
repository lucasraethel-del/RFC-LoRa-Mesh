// RFCServices.h
// Funktionsdeklarationen als gemeinsame Schnittstelle zwischen den Headern.
// So dürfen Module einander aufrufen, ohne von der Reihenfolge ihrer Definitionen abzuhängen.

#pragma once
#include "RFCState.h"

void IRAM_ATTR onRadioInterrupt();
uint32_t cooldown();
uint32_t txPause(size_t size);
void event(const char* type, uint32_t id = 0, int code = 0);
void status(const char* type);
void beginReceive();
int transmitPacket(const rfc::Packet& p);
void pollButton();
void pollRegistration();
bool handleAssignment(const rfc::Packet& p);
void handlePacket(const rfc::Packet& p, float rssi, float snr);
void pollRadio();
void command(const char* line);
void pollSerial();

// Posteingang: Definitionen stehen in RFCInbox.h, Aufrufe auch im Mesh-Scheduler.
void pollInbox();
void confirmDisplayedMessage();
bool handleReadOk(const rfc::Packet& p);
void onMeshTransmitted(const rfc::Packet& p, int result);
