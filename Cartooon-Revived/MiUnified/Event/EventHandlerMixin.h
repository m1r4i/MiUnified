#pragma once
#include "Event.h"
#include "EventVisitor.h"

class EventHandlerMixin : public EventVisitor {
public:
    void HandleEvent(Event& e) { e.Accept(*this); }
};
