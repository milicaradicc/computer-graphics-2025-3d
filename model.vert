#include <iostream>
#include <vector>
#include <string>
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "shader.hpp"
#include "model.hpp"

enum PassengerState { WALKING_TO_DOOR, WALKING_TO_SEATS, FROM_SEATS_TO_DOOR, EXITING_BUS };

struct Passenger {
    glm::vec3 pos;
    bool entering;
    bool active = true;
    PassengerState state;
    int modelID; // ID modela od 0 do 14
    float walkSpeed = 1.2f;
    float totalTime = 0.0f;

    Passenger(glm::vec3 p, bool ent, int id) : pos(p), entering(ent), modelID(id) {
        state = ent ? WALKING_TO_DOOR : FROM_SEATS_TO_DOOR;
        totalTime = (float)(rand() % 100) / 10.0f;
    }

    // Provera da li je putnik trenutno u "zoni vrata" (kritična zona)
    bool isInDoorway() {
        if (entering) return (state == WALKING_TO_DOOR && pos.x < 1.5f);
        else return (state == EXITING_BUS && pos.x < 1.5f);
    }

    void update(float dt) {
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
                if (pos.z > 5.0f) active = false;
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
                if (pos.x > 4.0f) active = false;
            }
        }
    }
};

// Globalne promenljive
float doorOpenFactor = 0.0f;
bool doorOpening = false;
float roadOffset = 0.0f;
float speed = 6.0f;
float fov = 45.0f;
int currentStation = 0;
bool atStation = false;
float stopTimer = 0.0f;
const float STATION_DISTANCE = 50.0f;

glm::vec3 cameraPos = glm::vec3(-0.7f, 0.6f, -0.5f);
glm::vec3 cameraFront = glm::vec3(0.0f, -0.1f, -1.0f);
glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);

bool firstMouse = true;
float yaw = -90.0f, pitch = 0.0f;
float lastX = 500.0f, lastY = 500.0f;

std::vector<Passenger> passengers;
std::vector<Model*> passengerModels; // Vektor svih 15 modela
std::vector<int> inBusModels;        // ID-evi modela koji su trenutno u busu

// Callbacks
void mouseCallback(GLFWwindow* window, double xposIn, double yposIn) {
    float xpos = (float)xposIn; float ypos = (float)yposIn;
    if (firstMouse) { lastX = xpos; lastY = ypos; firstMouse = false; }
    float xoffset = (xpos - lastX) * 0.1f; float yoffset = (lastY - ypos) * 0.1f;
    lastX = xpos; lastY = ypos;
    yaw += xoffset; pitch += yoffset;
    if (yaw < -180.0f) yaw = -180.0f;
    if (yaw > 0.0f)    yaw = 0.0f;
    if (pitch > 89.0f) pitch = 89.0f;
    if (pitch < -89.0f) pitch = -89.0f;

    glm::vec3 front;
    front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    front.y = sin(glm::radians(pitch));
    front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(front);
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (action == GLFW_PRESS && atStation && doorOpenFactor > 0.9f) {

        // Provera: Da li je bilo ko (ulazni ili izlazni) u zoni vrata?
        for (auto& p : passengers) {
            if (p.isInDoorway()) return; // Ako je neko u vratima, blokiraj klik
        }

        if (button == GLFW_MOUSE_BUTTON_LEFT) {
            // Putnik ulazi: Nasumičan model od 0 do 14
            int randomID = rand() % 15;
            passengers.push_back(Passenger(glm::vec3(3.5f, -0.1f, -0.5f), true, randomID));
        }
        else if (button == GLFW_MOUSE_BUTTON_RIGHT) {
            // Putnik izlazi: Samo ako ima putnika u autobusu
            if (!inBusModels.empty()) {
                int modelToExit = inBusModels.back(); // Uzimamo poslednjeg koji je ušao
                inBusModels.pop_back();
                passengers.push_back(Passenger(glm::vec3(0.5f, -0.1f, 3.0f), false, modelToExit));
            }
        }
    }
}

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) glfwSetWindowShouldClose(window, true);
}

// Rendering funkcije (ostaju identične)
void drawNumber(Shader& shader, int num, glm::mat4 basePos) {
    shader.setBool("uIsCircle", false);
    shader.setVec4("uColor", glm::vec4(1.0f, 1.0f, 1.0f, 1.0f));
    float s = 0.06f;
    auto drawSeg = [&](float tx, float ty, float sx, float sy) {
        glm::mat4 seg = glm::translate(basePos, glm::vec3(tx, ty, 0.075f));
        seg = glm::scale(seg, glm::vec3(sx, sy, 0.02f));
        shader.setMat4("uM", seg);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        };
    bool segs[10][7] = {
        {1,1,1,0,1,1,1}, {0,0,1,0,0,1,0}, {1,0,1,1,1,0,1}, {1,0,1,1,0,1,1}, {0,1,1,1,0,1,0},
        {1,1,0,1,0,1,1}, {1,1,0,1,1,1,1}, {1,0,1,0,0,1,0}, {1,1,1,1,1,1,1}, {1,1,1,1,0,1,1}
    };
    int n = num % 10;
    if (segs[n][0]) drawSeg(0.0f, 0.25f, 0.3f, s); if (segs[n][1]) drawSeg(-0.15f, 0.12f, s, 0.25f);
    if (segs[n][2]) drawSeg(0.15f, 0.12f, s, 0.25f); if (segs[n][3]) drawSeg(0.0f, 0.0f, 0.3f, s);
    if (segs[n][4]) drawSeg(-0.15f, -0.12f, s, 0.25f); if (segs[n][5]) drawSeg(0.15f, -0.12f, s, 0.25f);
    if (segs[n][6]) drawSeg(0.0f, -0.25f, 0.3f, s);
}

void drawStation(Shader& shader, int stationIndex, float nextPos, float offset) {
    float z = -(nextPos - offset) - 2.0f;
    if (z > -60.0f && z < 10.0f) {
        shader.setBool("uIsCircle", false);
        glm::mat4 pole = glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(2.5f, 0.6f, z)), glm::vec3(0.1f, 1.6f, 0.1f));
        shader.setMat4("uM", pole); shader.setVec4("uColor", glm::vec4(0.4f, 0.4f, 0.4f, 1.0f));
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glm::mat4 signCenter = glm::translate(glm::mat4(1.0f), glm::vec3(2.5f, 1.5f, z));
        shader.setBool("uIsCircle", true);
        shader.setMat4("uM", glm::scale(signCenter, glm::vec3(0.9f, 0.9f, 0.05f)));
        shader.setVec4("uColor", glm::vec4(0.9f, 0.0f, 0.0f, 1.0f));
        glDrawArrays(GL_TRIANGLES, 0, 36);
        drawNumber(shader, (stationIndex + 1) % 10, signCenter);
    }
}

void drawRoad(Shader& shader, float offset) {
    shader.setBool("uIsCircle", false);
    glm::mat4 asphalt = glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.15f, -10.0f)), glm::vec3(15.0f, 0.01f, 120.0f));
    shader.setMat4("uM", asphalt); shader.setVec4("uColor", glm::vec4(0.08f, 0.08f, 0.09f, 1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);
    for (int i = 0; i < 20; i++) {
        float lineZ = -50.0f + fmod(offset * 5.0f + (i * 7.0f), 80.0f);
        glm::mat4 line = glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.14f, lineZ)), glm::vec3(0.2f, 0.01f, 2.0f));
        shader.setMat4("uM", line); shader.setVec4("uColor", glm::vec4(1.0f, 1.0f, 1.0f, 1.0f));
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }
}

void drawBus(Shader& shader, float openFactor) {
    shader.setBool("uIsCircle", false);
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0, -0.1f, 1)), glm::vec3(3, 0.1f, 6)));
    shader.setVec4("uColor", glm::vec4(0.9, 0.9, 0, 1)); glDrawArrays(GL_TRIANGLES, 0, 36);
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0, 1.5f, 1)), glm::vec3(3, 0.1f, 6)));
    shader.setVec4("uColor", glm::vec4(0.5, 0.1, 0.7, 1)); glDrawArrays(GL_TRIANGLES, 0, 36);
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(-1.5f, 0.7f, 1)), glm::vec3(0.1f, 1.6f, 6)));
    shader.setVec4("uColor", glm::vec4(0.7, 0, 0, 1)); glDrawArrays(GL_TRIANGLES, 0, 36);
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(1.5f, 0.5f, -1.5f)), glm::vec3(0.1f, 2.0f, 1.0f)));
    shader.setVec4("uColor", glm::vec4(0.0, 0.8, 0.0, 1)); glDrawArrays(GL_TRIANGLES, 0, 36);
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(1.5f, 0.5f, 1.45f)), glm::vec3(0.1f, 2.0f, 2.7f)));
    shader.setVec4("uColor", glm::vec4(0.0, 0.8, 0.0, 1)); glDrawArrays(GL_TRIANGLES, 0, 36);
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.5f, 4.0f)), glm::vec3(3.0f, 2.0f, 0.1f)));
    shader.setVec4("uColor", glm::vec4(0.2, 0.2, 0.25, 1)); glDrawArrays(GL_TRIANGLES, 0, 36);
    glm::mat4 door = glm::translate(glm::mat4(1.0f), glm::vec3(1.5f + 0.12f * openFactor, 0.5f, -0.5f + 1.1f * openFactor));
    shader.setMat4("uM", glm::scale(door, glm::vec3(0.08f, 2.0f, 1.2f)));
    shader.setVec4("uColor", glm::vec4(0.4, 0.05, 0.05, 1)); glDrawArrays(GL_TRIANGLES, 0, 36);
    glm::mat4 dashTop = glm::rotate(glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.1f, -1.85f)), glm::radians(-60.0f), glm::vec3(1, 0, 0));
    shader.setMat4("uM", glm::scale(dashTop, glm::vec3(3, 0.4f, 0.1f)));
    shader.setVec4("uColor", glm::vec4(0.1, 0.1, 0.12, 1)); glDrawArrays(GL_TRIANGLES, 0, 36);
}

int main(void) {
    if (!glfwInit()) return -1;
    GLFWmonitor* m = glfwGetPrimaryMonitor(); const GLFWvidmode* v = glfwGetVideoMode(m);
    GLFWwindow* window = glfwCreateWindow(v->width, v->height, "Bus Simulator Pro", m, NULL);
    glfwMakeContextCurrent(window); glewInit();
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetKeyCallback(window, keyCallback);
    glEnable(GL_DEPTH_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    Shader mainShader("basic.vert", "basic.frag");

    // Učitavanje svih 15 modela
    for (int i = 1; i <= 15; i++) {
        std::string path = "C:\\Users\\Lenovo\\Downloads\\models\\person" + std::to_string(i) + "\\model_mesh.obj";
        passengerModels.push_back(new Model(path));
    }

    float vertices[] = {
        -0.5f,-0.5f,-0.5f, 0,0,  0.5f,-0.5f,-0.5f, 1,0,  0.5f, 0.5f,-0.5f, 1,1,
         0.5f, 0.5f,-0.5f, 1,1, -0.5f, 0.5f,-0.5f, 0,1, -0.5f,-0.5f,-0.5f, 0,0,
        -0.5f,-0.5f, 0.5f, 0,0,  0.5f,-0.5f, 0.5f, 1,0,  0.5f, 0.5f, 0.5f, 1,1,
         0.5f, 0.5f, 0.5f, 1,1, -0.5f, 0.5f, 0.5f, 0,1, -0.5f,-0.5f, 0.5f, 0,0,
        -0.5f, 0.5f, 0.5f, 1,0, -0.5f, 0.5f,-0.5f, 1,1, -0.5f,-0.5f,-0.5f, 0,1,
        -0.5f,-0.5f,-0.5f, 0,1, -0.5f,-0.5f, 0.5f, 0,0, -0.5f, 0.5f, 0.5f, 1,0,
         0.5f, 0.5f, 0.5f, 1,0,  0.5f, 0.5f,-0.5f, 1,1,  0.5f,-0.5f,-0.5f, 0,1,
         0.5f,-0.5f,-0.5f, 0,1,  0.5f,-0.5f, 0.5f, 0,0,  0.5f, 0.5f, 0.5f, 1,0,
        -0.5f,-0.5f,-0.5f, 0,1,  0.5f,-0.5f,-0.5f, 1,1,  0.5f,-0.5f, 0.5f, 1,0,
         0.5f,-0.5f, 0.5f, 1,0, -0.5f,-0.5f, 0.5f, 0,0, -0.5f,-0.5f,-0.5f, 0,1,
        -0.5f, 0.5f,-0.5f, 0,1,  0.5f, 0.5f,-0.5f, 1,1,  0.5f, 0.5f, 0.5f, 1,0,
         0.5f, 0.5f, 0.5f, 1,0, -0.5f, 0.5f, 0.5f, 0,1, -0.5f, 0.5f,-0.5f, 0,1
    };

    unsigned int VAO, VBO; glGenVertexArrays(1, &VAO); glGenBuffers(1, &VBO);
    glBindVertexArray(VAO); glBindBuffer(GL_ARRAY_BUFFER, VBO); glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0); glEnableVertexAttribArray(0);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float))); glEnableVertexAttribArray(2);

    float lastTime = 0.0f;
    while (!glfwWindowShouldClose(window)) {
        float dt = (float)glfwGetTime() - lastTime; lastTime = (float)glfwGetTime();

        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) fov = glm::max(fov - 30.0f * dt, 15.0f);
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) fov = glm::min(fov + 30.0f * dt, 45.0f);

        float nextPos = (currentStation + 1) * STATION_DISTANCE;
        if (!atStation && roadOffset >= nextPos) { atStation = true; doorOpening = true; stopTimer = 10.0f; }

        if (atStation) {
            stopTimer -= dt;
            if (stopTimer <= 0) { atStation = false; doorOpening = false; currentStation++; }
        }
        else { roadOffset += speed * dt; }
        doorOpenFactor = doorOpening ? glm::min(doorOpenFactor + 1.2f * dt, 1.0f) : glm::max(doorOpenFactor - 1.2f * dt, 0.0f);

        for (auto it = passengers.begin(); it != passengers.end(); ) {
            it->update(dt);
            if (!it->active) {
                // Ako je putnik ušao (entering bio true), dodaj ga u "memoriju" busa
                if (it->entering) inBusModels.push_back(it->modelID);
                it = passengers.erase(it);
            }
            else ++it;
        }

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        mainShader.use();
        int w, h; glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        mainShader.setMat4("uP", glm::perspective(glm::radians(fov), (float)w / h, 0.1f, 100.0f));
        mainShader.setMat4("uV", glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp));

        drawRoad(mainShader, roadOffset);
        drawStation(mainShader, currentStation, nextPos, roadOffset);
        drawBus(mainShader, doorOpenFactor);

        mainShader.setBool("uHasTexture", true);
        for (auto& p : passengers) {
            glm::mat4 mPas = glm::translate(glm::mat4(1.0f), p.pos);
            mPas = glm::translate(mPas, glm::vec3(0, abs(sin(p.totalTime * 10.0f)) * 0.05f, 0));
            mPas = glm::scale(mPas, glm::vec3(0.4f));

            float angle = 0.0f;
            if (p.entering) {
                angle = (p.state == WALKING_TO_DOOR) ? -90.0f : 45.0;
            }
            else {
                angle = (p.state == FROM_SEATS_TO_DOOR) ? 0.0f : 90.0f;
            }

            mPas = glm::rotate(mPas, glm::radians(angle), glm::vec3(0, 1, 0));
            mainShader.setMat4("uM", mPas);
            mainShader.setVec4("uColor", glm::vec4(1.0f));

            // Crtanje tačnog modela na osnovu modelID-a
            passengerModels[p.modelID]->Draw(mainShader);
        }
        mainShader.setBool("uHasTexture", false);

        glBindVertexArray(VAO);
        glDepthMask(GL_FALSE);
        mainShader.setBool("uIsCircle", false);
        mainShader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.5f, -2.04f)), glm::vec3(3, 2, 0.05f)));
        mainShader.setVec4("uColor", glm::vec4(0.6f, 0.8f, 1.0f, 0.25f));
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glDepthMask(GL_TRUE);

        glfwSwapBuffers(window); glfwPollEvents();
    }

    // Cleanup
    for (auto m : passengerModels) delete m;

    glfwTerminate(); return 0;
}