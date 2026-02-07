#include <iostream>
#include <vector>
#include <deque>
#include <string>
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "shader.hpp"
#include "model.hpp"

// Globalne promenljive za stanja (Zahtev projekta)
bool depthEnabled = true;
bool cullingEnabled = false;

// Logika za putnike i vrata
std::vector<Model*> passengerModels;
std::deque<int> passengersInBus;
bool isDoorOccupied = false;
Model* steeringWheelModel;
Model* controllerModel;
unsigned int steeringWheelTextureID;
unsigned int controllerTextureID;
// Na početku fajla, dodaj globalne promenljive za teksture
unsigned int busTextureID;
unsigned int floorTextureID;

// Kontrola promenljive
bool controllerInBus = false;
bool controllerActive = false;
glm::vec3 controllerPos = glm::vec3(0.0f);

enum PassengerState { WALKING_TO_DOOR, WALKING_TO_SEATS, FROM_SEATS_TO_DOOR, EXITING_BUS };

struct Passenger {
    glm::vec3 pos;
    bool entering;
    bool active = true;
    PassengerState state;
    float walkSpeed = 2.5f;
    float totalTime = 0.0f;
    int modelIndex;
    bool isController = false;

    Passenger(glm::vec3 p, bool ent, int mIdx, bool ctrl = false)
        : pos(p), entering(ent), modelIndex(mIdx), isController(ctrl) {
        state = ent ? WALKING_TO_DOOR : FROM_SEATS_TO_DOOR;
        totalTime = (float)(rand() % 100) / 10.0f;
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
};

// Globalne promenljive za bus i kameru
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

// --- CALLBACKS ---

void mouseCallback(GLFWwindow* window, double xposIn, double yposIn) {
    float xpos = (float)xposIn; float ypos = (float)yposIn;
    if (firstMouse) { lastX = xpos; lastY = ypos; firstMouse = false; }
    float xoffset = (xpos - lastX) * 0.1f; float yoffset = (lastY - ypos) * 0.1f;
    lastX = xpos; lastY = ypos;
    yaw += xoffset; pitch += yoffset;
    if (yaw < -180.0f) yaw = -180.0f;
    if (yaw > 0.0f) yaw = 0.0f;
    if (pitch > 89.0f) pitch = 89.0f;
    if (pitch < -89.0f) pitch = -89.0f;

    glm::vec3 front;
    front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    front.y = sin(glm::radians(pitch));
    front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(front);
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    // Dozvoli interakciju samo ako kontrola nije aktivna
    if (action == GLFW_PRESS && atStation && doorOpenFactor > 0.8f && !isDoorOccupied && !controllerActive) {
        if (button == GLFW_MOUSE_BUTTON_LEFT) {
            int mIdx = rand() % 15;
            passengers.push_back(Passenger(glm::vec3(2.5f, -0.1f, -0.5f), true, mIdx));
            passengersInBus.push_back(mIdx);
        }
        else if (button == GLFW_MOUSE_BUTTON_RIGHT && !passengersInBus.empty()) {
            int mIdx = passengersInBus.front();
            passengersInBus.pop_front();
            passengers.push_back(Passenger(glm::vec3(0.5f, -0.1f, 1.5f), false, mIdx));
        }
    }
}

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action == GLFW_PRESS) {
        if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, true);
        if (key == GLFW_KEY_D) {
            depthEnabled = !depthEnabled;
            if (depthEnabled) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
        }
        if (key == GLFW_KEY_C) {
            cullingEnabled = !cullingEnabled;
            if (cullingEnabled) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
        }
        // Taster K za pozivanje kontrole
        if (key == GLFW_KEY_K && atStation && doorOpenFactor > 0.8f && !isDoorOccupied && !controllerInBus && !controllerActive) {
            controllerActive = true;
            passengers.push_back(Passenger(glm::vec3(2.5f, -0.1f, -0.5f), true, -1, true));
        }
    }
}

// --- RENDERING FUNKCIJE ---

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
    shader.setBool("uHasTexture", true);

    // Pod sa teksturom
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, floorTextureID);
    glUniform1i(glGetUniformLocation(shader.ID, "uDiffMap1"), 0);

    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0, -0.1f, 1)), glm::vec3(3, 0.1f, 6)));
    shader.setVec4("uColor", glm::vec4(1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

    // Prebaci na bus teksturu za ostale delove
    glBindTexture(GL_TEXTURE_2D, busTextureID);

    // Krov sa teksturom
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0, 1.5f, 1)), glm::vec3(3, 0.1f, 6)));
    shader.setVec4("uColor", glm::vec4(1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

    // Levi zid sa teksturom
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(-1.5f, 0.7f, 1)), glm::vec3(0.1f, 1.6f, 6)));
    shader.setVec4("uColor", glm::vec4(1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

    // Desni zid - prednji deo sa teksturom
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(1.5f, 0.5f, -1.5f)), glm::vec3(0.1f, 2.0f, 1.0f)));
    shader.setVec4("uColor", glm::vec4(1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

    // Desni zid - zadnji deo sa teksturom
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(1.5f, 0.5f, 1.45f)), glm::vec3(0.1f, 2.0f, 2.7f)));
    shader.setVec4("uColor", glm::vec4(1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

    // Zadnji zid sa teksturom
    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.5f, 4.0f)), glm::vec3(3.0f, 2.0f, 0.1f)));
    shader.setVec4("uColor", glm::vec4(1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

    // Vrata sa teksturom
    glm::mat4 door = glm::translate(glm::mat4(1.0f), glm::vec3(1.5f + 0.12f * openFactor, 0.5f, -0.5f + 1.1f * openFactor));
    shader.setMat4("uM", glm::scale(door, glm::vec3(0.08f, 2.0f, 1.2f)));
    shader.setVec4("uColor", glm::vec4(0.6, 0.3, 0.3, 1));
    glDrawArrays(GL_TRIANGLES, 0, 36);

    // Isključi teksturu za kontrolnu tablu
    shader.setBool("uHasTexture", false);

    glm::mat4 dashBasePos = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.1f, -1.85f));
    glm::mat4 dashTop = glm::rotate(dashBasePos, glm::radians(-60.0f), glm::vec3(1, 0, 0));
    shader.setMat4("uM", glm::scale(dashTop, glm::vec3(3.0f, 0.4f, 0.1f)));
    shader.setVec4("uColor", glm::vec4(0.1f, 0.1f, 0.12f, 1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

    // --- VOLAN ---
    shader.setBool("uHasTexture", true);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, steeringWheelTextureID);
    glUniform1i(glGetUniformLocation(shader.ID, "uDiffMap1"), 0);

    glm::mat4 wheelM = dashTop;
    wheelM = glm::translate(wheelM, glm::vec3(-0.8f, 0.0f, 0.15f));
    wheelM = glm::scale(wheelM, glm::vec3(0.3f));
    float wheelRotation = 0.0f;
    if (!atStation) wheelRotation = sin(glfwGetTime() * 3.0f) * 40.0f;
    wheelM = glm::rotate(wheelM, glm::radians(wheelRotation), glm::vec3(0, 0, 1));
    wheelM = glm::rotate(wheelM, glm::radians(90.0f), glm::vec3(1, 0, 0));

    shader.setMat4("uM", wheelM);
    shader.setVec4("uColor", glm::vec4(1.0f));
    steeringWheelModel->Draw(shader);

    glBindTexture(GL_TEXTURE_2D, 0);
    shader.setBool("uHasTexture", false);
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
    glCullFace(GL_BACK);

    Shader mainShader("basic.vert", "basic.frag");

    steeringWheelModel = new Model("C:/Users/Lenovo/Downloads/models/wheel/model_mesh.obj");
    steeringWheelTextureID = TextureFromFile("model_texture.jpg", "C:/Users/Lenovo/Downloads/models/wheel");

    controllerModel = new Model("C:/Users/Lenovo/Downloads/models/controller/model_mesh.obj");
    controllerTextureID = TextureFromFile("model_texture.jpg", "C:/Users/Lenovo/Downloads/models/controller");

    busTextureID = TextureFromFile("metal_texture.jpeg", "C:/Users/Lenovo/Downloads/models");
    floorTextureID = TextureFromFile("floor_texture.jpeg", "C:/Users/Lenovo/Downloads/models");

    for (int i = 1; i <= 15; i++) {
        std::string path = "C:/Users/Lenovo/Downloads/models/person" + std::to_string(i) + "/model_mesh.obj";
        passengerModels.push_back(new Model(path));
    }

    // ISPRAVLJENI VERTEKSI
    float vertices[] = {
        // Pozicija            // Normala           // Tekstura
        // Back
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 1.0f,
        // Front
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 0.0f,
        // Left
        -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
        -0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
        -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
        -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
        // Right
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
         // Bottom
         -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,
          0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 1.0f,
          0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
          0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
         -0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 0.0f,
         -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,
         // Top
         -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f,
          0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
          0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 1.0f,
          0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
         -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f,
         -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 0.0f
    };

    unsigned int VAO, VBO; glGenVertexArrays(1, &VAO); glGenBuffers(1, &VBO);
    glBindVertexArray(VAO); glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    // Position
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0); glEnableVertexAttribArray(0);
    // Normal
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float))); glEnableVertexAttribArray(1);
    // TexCoords
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float))); glEnableVertexAttribArray(2);

    float lastTime = 0.0f;

    while (!glfwWindowShouldClose(window)) {
        float dt = (float)glfwGetTime() - lastTime; lastTime = (float)glfwGetTime();

        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) fov = glm::max(fov - 30.0f * dt, 15.0f);
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) fov = glm::min(fov + 30.0f * dt, 45.0f);

        float nextPos = (currentStation + 1) * STATION_DISTANCE;
        if (!atStation && roadOffset >= nextPos) {
            atStation = true;
            doorOpening = true;
            stopTimer = 15.0f;

            // Kontrola automatski izlazi na sledećoj stanici
            if (controllerInBus) {
                controllerActive = true;
                passengers.push_back(Passenger(glm::vec3(0.5f, -0.1f, 1.5f), false, -1, true));
            }
        }

        if (atStation) {
            stopTimer -= dt;
            if (stopTimer <= 0) { atStation = false; doorOpening = false; currentStation++; }
        }
        else { roadOffset += speed * dt; }
        doorOpenFactor = doorOpening ? glm::min(doorOpenFactor + 1.2f * dt, 1.0f) : glm::max(doorOpenFactor - 1.2f * dt, 0.0f);

        bool anyoneInDoorZone = false;
        for (auto it = passengers.begin(); it != passengers.end(); ) {
            it->update(dt);
            if (it->entering && it->state == WALKING_TO_DOOR) anyoneInDoorZone = true;
            if (!it->entering && it->state == EXITING_BUS) anyoneInDoorZone = true;
            if (!it->active) it = passengers.erase(it); else ++it;
        }
        isDoorOccupied = anyoneInDoorZone;

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        mainShader.use();

        mainShader.setVec3("uViewPos", cameraPos);

        int w, h; glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        mainShader.setMat4("uP", glm::perspective(glm::radians(fov), (float)w / h, 0.1f, 100.0f));
        mainShader.setMat4("uV", glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp));

        glBindVertexArray(VAO);
        drawRoad(mainShader, roadOffset);
        drawStation(mainShader, currentStation, nextPos, roadOffset);
        drawBus(mainShader, doorOpenFactor);

        mainShader.setBool("uHasTexture", true);
        mainShader.setBool("uIsPassenger", true);

        for (auto& p : passengers) {
            glm::mat4 mPas = glm::translate(glm::mat4(1.0f), p.pos);
            mPas = glm::translate(mPas, glm::vec3(0, 0.5f + abs(sin(p.totalTime * 8.0f)) * 0.03f, 0));
            mPas = glm::scale(mPas, glm::vec3(0.4f));
            float angle = 0.0f;
            if (p.entering) angle = (p.state == WALKING_TO_DOOR) ? -90.0f : 180.0f;
            else angle = (p.state == FROM_SEATS_TO_DOOR) ? 0.0f : 90.0f;
            mPas = glm::rotate(mPas, glm::radians(angle), glm::vec3(0, 1, 0));
            mainShader.setMat4("uM", mPas);
            mainShader.setVec4("uColor", glm::vec4(1.0f));

            // Ako je kontrola, koristi controller model, inače običan putnik
            if (p.isController) {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, controllerTextureID);
                glUniform1i(glGetUniformLocation(mainShader.ID, "uDiffMap1"), 0);
                controllerModel->Draw(mainShader);
            }
            else {
                passengerModels[p.modelIndex]->Draw(mainShader);
            }
        }

        mainShader.setBool("uIsPassenger", false);
        mainShader.setBool("uHasTexture", false);

        // Prozori (Transparency)
        glBindVertexArray(VAO);

        if (cullingEnabled) glDisable(GL_CULL_FACE);

        glDepthMask(GL_FALSE);
        mainShader.setBool("uIsCircle", false);
        mainShader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.5f, -2.04f)), glm::vec3(3, 2, 0.05f)));
        mainShader.setVec4("uColor", glm::vec4(0.6f, 0.8f, 1.0f, 0.25f));
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glDepthMask(GL_TRUE);

        if (cullingEnabled) glEnable(GL_CULL_FACE);

        glfwSwapBuffers(window); glfwPollEvents();
    }

    for (auto m : passengerModels) delete m;
    delete steeringWheelModel;
    delete controllerModel;
    glfwTerminate(); return 0;
}