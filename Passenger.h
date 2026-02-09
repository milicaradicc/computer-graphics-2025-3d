#ifndef PASSENGER_H
#define PASSENGER_H

#include <glm/glm.hpp>

enum PassengerState {
    WALKING_TO_DOOR,
    WALKING_TO_SEATS,
    FROM_SEATS_TO_DOOR,
    EXITING_BUS
};

struct Passenger {
    glm::vec3 pos;
    bool entering;
    bool active;
    PassengerState state;
    float walkSpeed;
    float totalTime;
    int modelIndex;
    bool isController;

    // Konstruktor
    Passenger(glm::vec3 p, bool ent, int mIdx, bool ctrl = false);

    // Metoda za ažuriranje
    void update(float dt);
};

#endif // PASSENGER_H