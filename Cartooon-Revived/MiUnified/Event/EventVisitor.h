#pragma once

struct HandDataEvent;
struct ThrowDetectedEvent;
struct ConnectionStatusEvent;

class EventVisitor {
public:
    virtual ~EventVisitor() = default;

    virtual void OnHandData(HandDataEvent&) {}
    virtual void OnThrowDetected(ThrowDetectedEvent&) {}
    virtual void OnConnectionStatus(ConnectionStatusEvent&) {}
};
