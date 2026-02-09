#include <iostream>
#include <vector>
#include <deque>
#include <string>
#include <map>
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <chrono>
#include <thread>
#include "stb_image.h"
#include "shader.hpp"
#include "model.hpp"
#include "Passenger.h"

const int TARGET_FPS = 75;
const double TARGET_FRAME_TIME = 1.0 / TARGET_FPS;
const int TOTAL_STATIONS = 10;
bool depthEnabled = true;
bool cullingEnabled = false;
std::vector<Model*> passengerModels;
std::deque<int> passengersInBus;
bool isDoorOccupied = false;
Model* steeringWheelModel;
Model* controllerModel;
unsigned int steeringWheelTextureID;
unsigned int controllerTextureID;
unsigned int busTextureID;
unsigned int floorTextureID;
unsigned int screenTextureID;
unsigned int inspectorTextureID;
unsigned int doorOpenedTextureID;
unsigned int doorClosedTextureID;
unsigned int passengerCounterTextures[100]; 
unsigned int busIconTextureID; 
std::map<char, unsigned int> letterTextures;
unsigned int digitTextures[10];
unsigned int textShaderID;
unsigned int VAOtext;
float doorOpenFactor = 0.0f;
bool doorOpening = false;
float roadOffset = 0.0f;
float speed = 6.0f;
float fov = 45.0f;
int currentStation = 0;
bool atStation = false;
float stopTimer = 0.0f;
float travelTimer = 0.0f;
const float STATION_DISTANCE = 50.0f;
const float TIME_BETWEEN_STATIONS = 8.0f;
const float TIME_AT_STATION = 10.0f;
glm::vec3 cameraPos = glm::vec3(-0.7f, 0.6f, -0.5f);
glm::vec3 cameraFront = glm::vec3(0.0f, -0.1f, -1.0f);
glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
bool firstMouse = true;
float yaw = -90.0f, pitch = 0.0f;
float lastX = 500.0f, lastY = 500.0f;
bool controllerInBus = false;
bool controllerActive = false;
glm::vec3 controllerPos = glm::vec3(0.0f);
int totalFines = 0;
std::vector<Passenger> passengers;

// Funkcija za učitavanje texture za text
void preprocessTexture(unsigned int& texture, const char* filepath) {
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    int width, height, channels;
    unsigned char* data = stbi_load(filepath, &width, &height, &channels, 4);
    if (data) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        stbi_image_free(data);
    }
}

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
    // interakcija samo ako kontrola nije aktivna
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
        if (key == GLFW_KEY_K && atStation && doorOpenFactor > 0.8f && !isDoorOccupied && !controllerInBus && !controllerActive) {
            controllerActive = true;
            passengers.push_back(Passenger(glm::vec3(2.5f, -0.1f, -0.5f), true, -1, true));
        }
    }
}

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

void drawPassengerCount(Shader& shader, int count, glm::mat4 dashTop) {
    // Pozicija brojača - gornji desni ugao ekrana, UGRAĐEN U EKRAN
    shader.setBool("uHasTexture", false);
    shader.setBool("uIsCircle", false);

    glm::mat4 counterBasePos = dashTop;
    counterBasePos = glm::translate(counterBasePos, glm::vec3(0.18f, 0.08f, 0.051f)); 

    int tens = (count / 10) % 10;
    int ones = count % 10;

    float digitScale = 0.05f;  

    glm::mat4 tensPos = glm::translate(counterBasePos, glm::vec3(-0.41f, 0.04f, 0.01f));
    tensPos = glm::scale(tensPos, glm::vec3(digitScale, digitScale, 0.01f));
    drawNumber(shader, tens, tensPos);

    glm::mat4 onesPos = glm::translate(counterBasePos, glm::vec3(-0.39f, 0.04f, 0.01f));
    onesPos = glm::scale(onesPos, glm::vec3(digitScale, digitScale, 0.01f));
    drawNumber(shader, ones, onesPos);
}

void drawFinesCount(Shader& shader, int fines, glm::mat4 dashTop) {
    shader.setBool("uHasTexture", false);
    shader.setBool("uIsCircle", false);

    glm::mat4 finesBasePos = dashTop;
    finesBasePos = glm::translate(finesBasePos, glm::vec3(0.18f, -0.02f, 0.051f)); 

    int hundreds = (fines / 100) % 10;
    int tens = (fines / 10) % 10;
    int ones = fines % 10;

    float digitScale = 0.05f;

    glm::mat4 hundredsPos = glm::translate(finesBasePos, glm::vec3(-0.41f, 0.1f, 0.01f));
    hundredsPos = glm::scale(hundredsPos, glm::vec3(digitScale, digitScale, 0.01f));
    drawNumber(shader, hundreds, hundredsPos);

    glm::mat4 tensPos = glm::translate(finesBasePos, glm::vec3(-0.39f, 0.1f, 0.01f));
    tensPos = glm::scale(tensPos, glm::vec3(digitScale, digitScale, 0.01f));
    drawNumber(shader, tens, tensPos);

    glm::mat4 onesPos = glm::translate(finesBasePos, glm::vec3(-0.37f, 0.1f, 0.01f));
    onesPos = glm::scale(onesPos, glm::vec3(digitScale, digitScale, 0.01f));
    drawNumber(shader, ones, onesPos);
}

void drawStationMap(Shader& shader, glm::mat4 dashTop, int currentStation, float progressToNext) {
    shader.setBool("uHasTexture", false);
    shader.setBool("uIsCircle", false);

    // Centralna pozicija mape - centar ekrana
    glm::mat4 mapBasePos = dashTop;
    mapBasePos = glm::translate(mapBasePos, glm::vec3(-0.05f, 0.0f, 0.052f));

    float stationSpacing = 0.30f / (TOTAL_STATIONS - 1); 
    float stationRadius = 0.012f; 

    std::vector<glm::vec2> stationPositions;
    for (int i = 0; i < TOTAL_STATIONS; i++) {
        float xOffset = -0.15f + i * stationSpacing;
        // vertikalno odstupanje za nepravilan oblik (sinusoidalni + random)
        float yOffset = sin(i * 0.8f) * 0.03f + cos(i * 1.2f) * 0.02f;
        stationPositions.push_back(glm::vec2(xOffset, yOffset));
    }

	// crvene zakrivljene linije koje povezuju stanice
    shader.setBool("uHasTexture", false);
    shader.setBool("uIsCircle", false);
    shader.setVec4("uColor", glm::vec4(0.8f, 0.0f, 0.0f, 1.0f)); 

    for (int i = 0; i < TOTAL_STATIONS; i++) {
        int nextIndex = (i + 1) % TOTAL_STATIONS; 

        glm::vec2 start = stationPositions[i];
        glm::vec2 end = stationPositions[nextIndex];

        // zakrivljeni segment između dve stanice pomoću malih pravougaonika
        int segments = 15; // broj malih segmenata za glatku krivu
        for (int j = 0; j < segments; j++) {
            float t1 = (float)j / segments;
            float t2 = (float)(j + 1) / segments;

            // kvadratna Bezier kriva za zakrivljenje
            glm::vec2 control = (start + end) * 0.5f;
            control.y += sin((float)i * 2.0f) * 0.02f; // Zakrivljenje

            auto bezier = [](glm::vec2 p0, glm::vec2 p1, glm::vec2 p2, float t) {
                float u = 1.0f - t;
                return u * u * p0 + 2.0f * u * t * p1 + t * t * p2;
                };

            glm::vec2 pos1 = bezier(start, control, end, t1);
            glm::vec2 pos2 = bezier(start, control, end, t2);

            // Vektor između dve tačke
            glm::vec2 dir = pos2 - pos1;
            float length = glm::length(dir);
            float angle = atan2(dir.y, dir.x);

            glm::vec2 midpoint = (pos1 + pos2) * 0.5f;

            glm::mat4 segment = mapBasePos;
            segment = glm::translate(segment, glm::vec3(midpoint.x, midpoint.y, 0.01f));
            segment = glm::rotate(segment, angle, glm::vec3(0, 0, 1));
            segment = glm::scale(segment, glm::vec3(length, 0.004f, 0.001f));

            shader.setMat4("uM", segment);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }
    }

    // stanice
    shader.setBool("uHasTexture", false);
    shader.setBool("uIsCircle", true);
    shader.setVec4("uColor", glm::vec4(0.8f, 0.0f, 0.0f, 1.0f)); 

    for (int i = 0; i < TOTAL_STATIONS; i++) {
        glm::vec2 stationPos = stationPositions[i];
        glm::mat4 stationDot = mapBasePos;
        stationDot = glm::translate(stationDot, glm::vec3(stationPos.x, stationPos.y, 0.01f));
        stationDot = glm::scale(stationDot, glm::vec3(stationRadius, stationRadius, 0.001f));

        shader.setMat4("uM", stationDot);
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }

    // brojevi
    shader.setBool("uHasTexture", false);
    shader.setBool("uIsCircle", false);

    for (int i = 0; i < TOTAL_STATIONS; i++) {
        glm::vec2 stationPos = stationPositions[i];
        int stationNumber = i % 10; 

        glm::mat4 numberPos = mapBasePos;
        numberPos = glm::translate(numberPos, glm::vec3(stationPos.x, stationPos.y + 0.025f, 0.01f));
        numberPos = glm::scale(numberPos, glm::vec3(0.015f, 0.015f, 0.001f));

        drawNumber(shader, stationNumber, numberPos);
    }

    // autobus
    int nextStationIndex = (currentStation + 1) % TOTAL_STATIONS;
    glm::vec2 currentStationPos = stationPositions[currentStation];
    glm::vec2 nextStationPos = stationPositions[nextStationIndex];

    // interpoliraj poziciju busa po Bezier krivoj
    glm::vec2 control = (currentStationPos + nextStationPos) * 0.5f;
    control.y += sin((float)currentStation * 2.0f) * 0.02f;

    auto bezier = [](glm::vec2 p0, glm::vec2 p1, glm::vec2 p2, float t) {
        float u = 1.0f - t;
        return u * u * p0 + 2.0f * u * t * p1 + t * t * p2;
        };

    glm::vec2 busPos = bezier(currentStationPos, control, nextStationPos, progressToNext);

    // izračunaj ugao rotacije autobusa na osnovu pravca kretanja
    float busAngle = 0.0f;
    if (progressToNext < 0.99f) {
        float delta = 0.01f;
        glm::vec2 nextBusPos = bezier(currentStationPos, control, nextStationPos,
            glm::min(progressToNext + delta, 1.0f));
        glm::vec2 direction = nextBusPos - busPos;
        busAngle = atan2(direction.y, direction.x);
    }

    shader.setBool("uHasTexture", true);
    shader.setBool("uIsCircle", false);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, busIconTextureID);
    glUniform1i(glGetUniformLocation(shader.ID, "uDiffMap1"), 0);

    glm::mat4 busDot = mapBasePos;
    busDot = glm::translate(busDot, glm::vec3(busPos.x, busPos.y, 0.011f));
    busDot = glm::rotate(busDot, busAngle, glm::vec3(0, 0, 1)); 
    busDot = glm::scale(busDot, glm::vec3(0.035f, 0.035f, 0.001f)); 

    shader.setMat4("uM", busDot);
    shader.setVec4("uColor", glm::vec4(1.0f)); 
    glDrawArrays(GL_TRIANGLES, 0, 36);

    glBindTexture(GL_TEXTURE_2D, 0);
    shader.setBool("uHasTexture", false);
}

void drawText(const std::string& text, float startX, float startY, float scale,
    unsigned int rectShader, unsigned int VAOrect) {
    float x = startX;
    for (char c : text) {
        if (letterTextures.find(c) == letterTextures.end()) continue;
        glUseProgram(rectShader);
        glUniform1f(glGetUniformLocation(rectShader, "uX"), x);
        glUniform1f(glGetUniformLocation(rectShader, "uY"), startY);
        glUniform1f(glGetUniformLocation(rectShader, "uS"), scale);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, letterTextures[c]);
        glUniform1i(glGetUniformLocation(rectShader, "uTex"), 0);
        glBindVertexArray(VAOrect);
        glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
        x += scale * 1.2f;
    }
}

void drawStation(Shader& shader, int stationIndex, float nextPos, float offset) {
    if (stationIndex >= TOTAL_STATIONS) return;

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
        drawNumber(shader, stationIndex % 10, signCenter);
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

void drawBus(Shader& shader, float openFactor, float progressToNextStation) {
    shader.setBool("uIsCircle", false);
    shader.setBool("uHasTexture", true);

    // Pod sa teksturom
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, floorTextureID);
    glUniform1i(glGetUniformLocation(shader.ID, "uDiffMap1"), 0);

    shader.setMat4("uM", glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0, -0.1f, 1)), glm::vec3(3, 0.1f, 6)));
    shader.setVec4("uColor", glm::vec4(1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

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

    shader.setBool("uHasTexture", false);

    glm::mat4 dashBasePos = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.1f, -1.85f));
    glm::mat4 dashTop = glm::rotate(dashBasePos, glm::radians(-60.0f), glm::vec3(1, 0, 0));
    shader.setMat4("uM", glm::scale(dashTop, glm::vec3(3.0f, 0.4f, 0.1f)));
    shader.setVec4("uColor", glm::vec4(0.1f, 0.1f, 0.12f, 1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

	// ekran sa teksturom, ugrađen u kontrolnu tablu
    shader.setBool("uHasTexture", true);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, screenTextureID);
    glUniform1i(glGetUniformLocation(shader.ID, "uDiffMap1"), 0);

    glm::mat4 screenM = dashTop;
    screenM = glm::translate(screenM, glm::vec3(0.0f, 0.0f, 0.05f)); 
    screenM = glm::scale(screenM, glm::vec3(0.5f, 0.28f, 0.02f));    
    shader.setMat4("uM", screenM);
    shader.setVec4("uColor", glm::vec4(1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

	// status vrata sa teksturom, ugrađen u kontrolnu tablu
    if (doorOpenFactor > 0.5f) {
        glBindTexture(GL_TEXTURE_2D, doorOpenedTextureID);
    }
    else {
        glBindTexture(GL_TEXTURE_2D, doorClosedTextureID);
    }
    glUniform1i(glGetUniformLocation(shader.ID, "uDiffMap1"), 0);

    glm::mat4 doorStatusM = dashTop;
    doorStatusM = glm::translate(doorStatusM, glm::vec3(-0.20f, -0.09f, 0.065f)); // Donji levi ugao
    doorStatusM = glm::rotate(doorStatusM, glm::radians(180.0f), glm::vec3(0, 0, 1));
    doorStatusM = glm::scale(doorStatusM, glm::vec3(0.10f, 0.10f, 0.001f));
    shader.setMat4("uM", doorStatusM);
    shader.setVec4("uColor", glm::vec4(1.0f));
    glDrawArrays(GL_TRIANGLES, 0, 36);

    // inspektor
    if (controllerInBus) {
        glBindTexture(GL_TEXTURE_2D, inspectorTextureID);
        glUniform1i(glGetUniformLocation(shader.ID, "uDiffMap1"), 0);

        glm::mat4 inspectorM = dashTop;
        inspectorM = glm::translate(inspectorM, glm::vec3(0.20f, -0.09f, 0.065f));
        inspectorM = glm::rotate(inspectorM, glm::radians(180.0f), glm::vec3(0, 0, 1));
        inspectorM = glm::scale(inspectorM, glm::vec3(0.10f, 0.10f, 0.001f));
        shader.setMat4("uM", inspectorM);
        shader.setVec4("uColor", glm::vec4(1.0f));
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }

    glBindTexture(GL_TEXTURE_2D, 0);
    shader.setBool("uHasTexture", false);

    drawStationMap(shader, dashTop, currentStation, progressToNextStation);

    int passengerCount = passengersInBus.size();
    drawPassengerCount(shader, passengerCount, dashTop);

    drawFinesCount(shader, totalFines, dashTop);

    // volan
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
    Shader textShader("text.vert", "text.frag");
    textShaderID = textShader.ID;

    steeringWheelModel = new Model("C:/Users/Lenovo/Downloads/models/wheel/model_mesh.obj");
    steeringWheelTextureID = TextureFromFile("model_texture.jpg", "C:/Users/Lenovo/Downloads/models/wheel");

    controllerModel = new Model("C:/Users/Lenovo/Downloads/models/controller/model_mesh.obj");
    controllerTextureID = TextureFromFile("model_texture.jpg", "C:/Users/Lenovo/Downloads/models/controller");

    busTextureID = TextureFromFile("metal_texture.jpeg", "C:/Users/Lenovo/Downloads/models");
    floorTextureID = TextureFromFile("floor_texture.jpeg", "C:/Users/Lenovo/Downloads/models");
    screenTextureID = TextureFromFile("background.png", "res");
    inspectorTextureID = TextureFromFile("inspector.png", "res");
    doorOpenedTextureID = TextureFromFile("opened.png", "res");
    doorClosedTextureID = TextureFromFile("closed.png", "res");
    busIconTextureID = TextureFromFile("bus.png", "res");

    for (int i = 1; i <= 15; i++) {
        std::string path = "C:/Users/Lenovo/Downloads/models/person" + std::to_string(i) + "/model_mesh.obj";
        passengerModels.push_back(new Model(path));
    }

    for (int i = 0; i < 10; i++) {
        std::string filepath = "res/" + std::to_string(i) + ".png";
        preprocessTexture(digitTextures[i], filepath.c_str());
        letterTextures['0' + i] = digitTextures[i];
    }

    for (char c = 'A'; c <= 'Z'; c++) {
        std::string filepath = "res/";
        filepath += c;
        filepath += ".png";
        unsigned tex;
        preprocessTexture(tex, filepath.c_str());
        letterTextures[c] = tex;
    }

    {
        unsigned texColon;
        preprocessTexture(texColon, "res/colon.png");
        letterTextures[':'] = texColon;
    }
    {
        unsigned texSpace;
        preprocessTexture(texSpace, "res/space.png");
        letterTextures[' '] = texSpace;
    }

    float textVerts[] = {
        0.0f, 0.0f,  0.0f, 1.0f,
        1.0f, 0.0f,  1.0f, 1.0f,
        1.0f, 1.0f,  1.0f, 0.0f,
        0.0f, 1.0f,  0.0f, 0.0f
    };
    unsigned int VBOtext;
    glGenVertexArrays(1, &VAOtext);
    glGenBuffers(1, &VBOtext);
    glBindVertexArray(VAOtext);
    glBindBuffer(GL_ARRAY_BUFFER, VBOtext);
    glBufferData(GL_ARRAY_BUFFER, sizeof(textVerts), textVerts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);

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
    auto frameStartTime = std::chrono::high_resolution_clock::now();

    while (!glfwWindowShouldClose(window)) {
        auto frameEndTime = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> frameDuration = frameEndTime - frameStartTime;

        if (frameDuration.count() < TARGET_FRAME_TIME) {
            auto sleepDuration = std::chrono::duration<double>(TARGET_FRAME_TIME - frameDuration.count());
            std::this_thread::sleep_for(sleepDuration);
        }

        frameStartTime = std::chrono::high_resolution_clock::now();

        float dt = (float)glfwGetTime() - lastTime; lastTime = (float)glfwGetTime();

        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) fov = glm::max(fov - 30.0f * dt, 15.0f);
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) fov = glm::min(fov + 30.0f * dt, 45.0f);

        float progressToNextStation = 0.0f;

        if (atStation) {
            // Na stanici - čekamo
            stopTimer -= dt;
            progressToNextStation = 1.0f; // Na stanici smo, dakle 100% progresa

            if (stopTimer <= 0) {
                atStation = false;
                doorOpening = false;
                travelTimer = 0.0f;
                currentStation++;

                if (currentStation >= TOTAL_STATIONS) {
                    currentStation = 0; // Reset na prvu stanicu (kružna ruta)
                    roadOffset = 0.0f;
                }
            }
        }
        else {
            // Putujemo ka sledećoj stanici
            travelTimer += dt;

            // Izračunaj progress (0.0 do 1.0) na osnovu vremena
            progressToNextStation = glm::min(travelTimer / TIME_BETWEEN_STATIONS, 1.0f);

            // Interpoliraj offset između trenutne i sledeće stanice
            float currentStationOffset = currentStation * STATION_DISTANCE;
            float nextStationOffset = (currentStation + 1) * STATION_DISTANCE;
            roadOffset = currentStationOffset + (nextStationOffset - currentStationOffset) * progressToNextStation;

            // Kad stignemo na stanicu
            if (progressToNextStation >= 1.0f) {
                atStation = true;
                doorOpening = true;
                stopTimer = TIME_AT_STATION;
                roadOffset = nextStationOffset;  

                if (controllerInBus) {
                    controllerActive = true;
                    passengers.push_back(Passenger(glm::vec3(0.5f, -0.1f, 1.5f), false, -1, true));

                    // kazne
                    int passengersWithoutController = (int)passengersInBus.size();
                    if (passengersWithoutController > 0) {
                        int finesThisStation = rand() % (passengersWithoutController + 1); // 0 do broja putnika
                        totalFines += finesThisStation;
                    }
                }
            }
        }

        float nextPos = (currentStation + 1) * STATION_DISTANCE;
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
        drawBus(mainShader, doorOpenFactor, progressToNextStation);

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