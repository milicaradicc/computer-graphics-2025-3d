#include "passenger.h"
#include <cstdlib>

extern bool controllerInBus;
extern bool controllerActive;

Passenger::Passenger(glm::vec3 p, bool ent, int mIdx, bool ctrl)
    : pos(p), entering(ent), modelIndex(mIdx), isController(ctrl),
    active(true), walkSpeed(2.5f), totalTime(0.0f) {
    state = ent ? WALKING_TO_DOOR : FROM_SEATS_TO_DOOR;
    totalTime = (float)(rand() % 100) / 10.0f;
}

void Passenger::update(float dt) {
    totalTime += dt;
    if (entering) {
        if (state == WALKING_TO_DOOR) {
            pos.x -= walkSpeed * dt;
            if (pos.x < 0.5f) {
                pos.x = 0.5f;
                state = WALKING_TO_SEATS;
            }
        }
        else if (state == WALKING_TO_SEATS) {
            pos.z += walkSpeed * dt;
            if (pos.z > 4.0f) {
                active = false;
                if (isController) {
                    controllerInBus = true;
                    controllerActive = false;
                }
            }
        }
    }
    else {
        if (state == FROM_SEATS_TO_DOOR) {
            pos.z -= walkSpeed * dt;
            if (pos.z < -0.5f) {
                pos.z = -0.5f;
                state = EXITING_BUS;
            }
        }
        else if (state == EXITING_BUS) {
            pos.x += walkSpeed * dt;
            if (pos.x > 3.0f) {
                active = false;
                if (isController) {
                    controllerInBus = false;
                    controllerActive = false;
                }
            }
        }
    }
}