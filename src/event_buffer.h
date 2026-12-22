//
// Created by Arad Ganir on 12/21/26.
//

#ifndef RIPTIDE_EVENT_BUFFER_H
#define RIPTIDE_EVENT_BUFFER_H

#include "events.h"

class EventBuffer {
public:
    void append(Event event) {
        events.push_back(event);
    }
    const Buffer* read() const {
        return &events;
    }
    void clear() {
        events.clear();
    }
private:
    Buffer events;
};

#endif //RIPTIDE_EVENT_BUFFER_H
