#pragma once
class EventVisitor; 

class Event {
public:
    bool handled = false;
    virtual ~Event() = default;
    virtual void Accept(EventVisitor& visitor) = 0;
};
