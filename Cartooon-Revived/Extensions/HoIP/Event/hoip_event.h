#pragma once
#include "../../../MiUnified/Event/Event.h"
#include "../../../MiUnified/Event/EventVisitor.h"
#include "../hoip_client.h"

struct HandDataEvent : public Event {
    hoip::HandFrame frame;
    void Accept(EventVisitor& v) override { v.OnHandData(*this); }
};

struct ThrowDetectedEvent : public Event {
    hoip::ThrowEvent event;
    void Accept(EventVisitor& v) override { v.OnThrowDetected(*this); }
};

struct ConnectionStatusEvent : public Event {
    bool connected;
    void Accept(EventVisitor& v) override { v.OnConnectionStatus(*this); }
};
