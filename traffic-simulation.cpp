#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <unistd.h> 

using namespace std;

const int WIDTH = 85;  
const int HEIGHT = 31; 
const int CX1 = 20;   
const int CX2 = 64;    
const int CY = 15;     
const int DETECTION_DIST = 8; 

const int MAX_WAIT_LIMIT = 15;
const int CLEARANCE_TIME = 2;  
const int MIN_GREEN = 5;       
const int MAX_GREEN = 30;       

const string RESET = "\033[0m";
const string RED_C = "\033[1;31m";
const string GREEN_C = "\033[1;32m";
const string YELLOW_C = "\033[1;33m";
const string GRAY_C = "\033[1;90m";
const string AMB_C = "\033[1;31;5m"; 

enum Direction { NORTH, SOUTH, EAST, WEST };
enum LightState { RED, GREEN };

struct Car {
    int id;
    int x, y;
    Direction dir;
    bool active;
    bool isAmbulance; 
    bool passedIntersection1; 
    bool passedIntersection2; 
};

struct TrafficLight {
    LightState state;
    int timer;
    int waitTime;
};

vector<Car> cars;
TrafficLight lights1[4]; 
TrafficLight lights2[4]; 
char displayGrid[HEIGHT][WIDTH];

int clearanceTimer1 = 0;
int clearanceTimer2 = 0;

bool emergencyActive1 = false;
bool emergencyActive2 = false;

void resetCursor() { cout << "\033[H"; }
void hideCursor() { cout << "\033[?25l"; }

bool isSafe(int x, int y) {
    for (const auto& c : cars) {
        if (c.active && c.x == x && c.y == y) return false;
    }
    return true;
}
int getDensity(int cx, Direction dir) {
    int count = 0;
    for (const auto& c : cars) {
        if (!c.active) continue;
        if (cx == CX1 && c.passedIntersection1) continue;
        if (cx == CX2 && c.passedIntersection2) continue;

        if (dir == NORTH && c.dir == SOUTH && c.y < CY && c.y >= CY - DETECTION_DIST) {
             if (abs(c.x - cx) < 5) count++; 
        }
        else if (dir == SOUTH && c.dir == NORTH && c.y > CY && c.y <= CY + DETECTION_DIST) {
             if (abs(c.x - cx) < 5) count++;
        }
        else if (dir == EAST && c.dir == WEST && c.x > cx && c.x <= cx + (DETECTION_DIST*2)) count++; 
        else if (dir == WEST && c.dir == EAST && c.x < cx && c.x >= cx - (DETECTION_DIST*2)) count++;
    }
    return count;
}

bool hasEmergency(int cx, Direction dir) {
    for (const auto& c : cars) {
        if (!c.active || !c.isAmbulance) continue; // Skip normal cars
        if (cx == CX1 && c.passedIntersection1) continue;
        if (cx == CX2 && c.passedIntersection2) continue;

        if (dir == NORTH && c.dir == SOUTH && c.y < CY && c.y >= CY - DETECTION_DIST) {
             if (abs(c.x - cx) < 5) return true;
        }
        else if (dir == SOUTH && c.dir == NORTH && c.y > CY && c.y <= CY + DETECTION_DIST) {
             if (abs(c.x - cx) < 5) return true;
        }
        else if (dir == EAST && c.dir == WEST && c.x > cx && c.x <= cx + (DETECTION_DIST*2)) return true; 
        else if (dir == WEST && c.dir == EAST && c.x < cx && c.x >= cx - (DETECTION_DIST*2)) return true;
    }
    return false;
}

void manageIntersection(TrafficLight lights[], int &clearanceTimer, bool &emergencyActive, int cx) {
    
    if (clearanceTimer > 0) {
        clearanceTimer--;
        return; 
    }

    int emergencyWinner = -1;
    for(int i=0; i<4; i++) {
        if (hasEmergency(cx, (Direction)i) && lights[i].state == RED) {
            emergencyWinner = i;
            break;
        }
    }

    emergencyActive = (emergencyWinner != -1);
    int activeIndex = -1;
    for (int i = 0; i < 4; i++) {
        if (lights[i].state == GREEN) {
            activeIndex = i;
            break;
        }
    }

    if (activeIndex != -1) {
        if (emergencyWinner != -1 && activeIndex != emergencyWinner) {
             lights[activeIndex].timer = 0; 
        }

        lights[activeIndex].timer--;
        lights[activeIndex].waitTime = 0; 
        
        if (lights[activeIndex].timer <= 0) {
            lights[activeIndex].state = RED;
            clearanceTimer = CLEARANCE_TIME; 
        }
        return; 
    }

    for (int i = 0; i < 4; i++) {
        if (lights[i].state == RED && getDensity(cx, (Direction)i) > 0) {
            lights[i].waitTime++;
        }
    }

    int winner = -1;

    if (emergencyWinner != -1) {
        winner = emergencyWinner;
    }
    else {
       
        int maxWait = -1;
        for (int i = 0; i < 4; i++) {
            if (lights[i].waitTime >= MAX_WAIT_LIMIT && lights[i].waitTime > maxWait) {
                maxWait = lights[i].waitTime;
                winner = i;
            }
        }
        if (winner == -1) {
            int maxDensity = -1;
            for (int i = 0; i < 4; i++) {
                int d = getDensity(cx, (Direction)i);
                if (d > maxDensity) { maxDensity = d; winner = i; }
            }
            if (maxDensity == 0) { static int r = 0; r = (r+1)%4; winner = r; }
        }
    }

    if (winner != -1) {
        int density = getDensity(cx, (Direction)winner);
        int calculatedTime = density * 3; 

        if (calculatedTime < MIN_GREEN) lights[winner].timer = MIN_GREEN;     
        else if (calculatedTime > MAX_GREEN) lights[winner].timer = MAX_GREEN;     
        else lights[winner].timer = calculatedTime; 

        if (winner == emergencyWinner) lights[winner].timer = 10; 

        lights[winner].state = GREEN;
        lights[winner].waitTime = 0; 
    }
}

void updateSignals() {
    manageIntersection(lights1, clearanceTimer1, emergencyActive1, CX1);
    manageIntersection(lights2, clearanceTimer2, emergencyActive2, CX2);
}

void spawnCar() {
    if (rand() % 2 != 0) return; 

    Car c; c.id = rand(); c.active = true; 
    c.passedIntersection1 = false; 
    c.passedIntersection2 = false;

    c.isAmbulance = (rand() % 100 < 3); 

    int r = rand() % 6; 
    if (r == 0) { c.x = CX1 - 2; c.y = 0; c.dir = SOUTH; }          
    else if (r == 1) { c.x = CX1 + 2; c.y = HEIGHT - 1; c.dir = NORTH; } 
    else if (r == 2) { c.x = 0; c.y = CY + 1; c.dir = EAST; }       
    else if (r == 3) { c.x = CX2 - 2; c.y = 0; c.dir = SOUTH; }          
    else if (r == 4) { c.x = CX2 + 2; c.y = HEIGHT - 1; c.dir = NORTH; } 
    else if (r == 5) { c.x = WIDTH - 1; c.y = CY - 1; c.dir = WEST; }    

    if (isSafe(c.x, c.y)) cars.push_back(c);
}

void moveCars() {
    for (auto& c : cars) {
        if (!c.active) continue;

        bool inBox1 = (c.x >= CX1 - 2 && c.x <= CX1 + 2 && c.y >= CY - 1 && c.y <= CY + 1);
        if (inBox1 && !c.passedIntersection1) {
            c.passedIntersection1 = true;
            int choice = rand() % 3; 
            if (c.dir == SOUTH) { if (choice == 1) { c.dir = WEST; c.y = CY - 1; } else if (choice == 2) { c.dir = EAST; c.y = CY + 1; } }
            else if (c.dir == NORTH) { if (choice == 1) { c.dir = EAST; c.y = CY + 1; } else if (choice == 2) { c.dir = WEST; c.y = CY - 1; } }
            else if (c.dir == WEST) { if (choice == 1) { c.dir = NORTH; c.x = CX1 + 2; } else if (choice == 2) { c.dir = SOUTH; c.x = CX1 - 2; } }
            else if (c.dir == EAST) { if (choice == 1) { c.dir = SOUTH; c.x = CX1 - 2; } else if (choice == 2) { c.dir = NORTH; c.x = CX1 + 2; } }
        }
        bool inBox2 = (c.x >= CX2 - 2 && c.x <= CX2 + 2 && c.y >= CY - 1 && c.y <= CY + 1);
        if (inBox2 && !c.passedIntersection2) {
            c.passedIntersection2 = true;
            int choice = rand() % 3; 
            if (c.dir == SOUTH) { if (choice == 1) { c.dir = WEST; c.y = CY - 1; } else if (choice == 2) { c.dir = EAST; c.y = CY + 1; } }
            else if (c.dir == NORTH) { if (choice == 1) { c.dir = EAST; c.y = CY + 1; } else if (choice == 2) { c.dir = WEST; c.y = CY - 1; } }
            else if (c.dir == WEST) { if (choice == 1) { c.dir = NORTH; c.x = CX2 + 2; } else if (choice == 2) { c.dir = SOUTH; c.x = CX2 - 2; } }
            else if (c.dir == EAST) { if (choice == 1) { c.dir = SOUTH; c.x = CX2 - 2; } else if (choice == 2) { c.dir = NORTH; c.x = CX2 + 2; } }
        }

        bool stop = false;
        if (!c.passedIntersection1) {
            if (abs(c.x - CX1) < 15 || (c.dir == WEST && c.x > CX1) || (c.dir == EAST && c.x < CX1)) {
                if (c.dir == SOUTH && c.y == CY - 3 && c.x < CX1 + 5 && c.x > CX1 - 5 && lights1[0].state == RED) stop = true;
                if (c.dir == NORTH && c.y == CY + 3 && c.x < CX1 + 5 && c.x > CX1 - 5 && lights1[1].state == RED) stop = true;
                if (c.dir == WEST  && c.x == CX1 + 6 && c.y < CY + 5 && c.y > CY - 5 && lights1[2].state == RED) stop = true; 
                if (c.dir == EAST  && c.x == CX1 - 6 && c.y < CY + 5 && c.y > CY - 5 && lights1[3].state == RED) stop = true;
            }
        }
        if (!c.passedIntersection2) {
            if (abs(c.x - CX2) < 15 || (c.dir == WEST && c.x > CX2) || (c.dir == EAST && c.x < CX2)) {
                if (c.dir == SOUTH && c.y == CY - 3 && c.x > CX2 - 5 && lights2[0].state == RED) stop = true;
                if (c.dir == NORTH && c.y == CY + 3 && c.x > CX2 - 5 && lights2[1].state == RED) stop = true;
                if (c.dir == WEST  && c.x == CX2 + 6 && lights2[2].state == RED) stop = true;
                if (c.dir == EAST  && c.x == CX2 - 6 && lights2[3].state == RED) stop = true; 
            }
        }
        if (stop) continue;

        int nextX = c.x; int nextY = c.y;
        if (c.dir == NORTH) nextY--; else if (c.dir == SOUTH) nextY++;
        else if (c.dir == EAST) nextX++; else if (c.dir == WEST) nextX--;

        if (isSafe(nextX, nextY)) { c.x = nextX; c.y = nextY; }
        if (c.x < 0 || c.x >= WIDTH || c.y < 0 || c.y >= HEIGHT) c.active = false;
    }
}

void draw() {
    resetCursor();
    for (int y = 0; y < HEIGHT; y++) for (int x = 0; x < WIDTH; x++) displayGrid[y][x] = ' ';

    for (int y = 0; y < HEIGHT; y++) {
        if (y < CY - 2 || y > CY + 2) {
            if (y % 2 != 0) { 
                displayGrid[y][CX1 - 4] = '|'; displayGrid[y][CX1] = '|'; displayGrid[y][CX1 + 4] = '|'; 
                displayGrid[y][CX2 - 4] = '|'; displayGrid[y][CX2] = '|'; displayGrid[y][CX2 + 4] = '|'; 
            }
        }
    }
    for (int x = 0; x < WIDTH; x++) {
        bool inIntersection1 = (x > CX1 - 4 && x < CX1 + 4);
        bool inIntersection2 = (x > CX2 - 4 && x < CX2 + 4);
        if (!inIntersection1 && !inIntersection2) {
            if (x % 2 == 0) { displayGrid[CY - 2][x] = '-'; displayGrid[CY][x] = '-'; displayGrid[CY + 2][x] = '-'; }
        }
    }

    for (const auto& c : cars) {
        if (c.active) {
            if (c.isAmbulance) displayGrid[c.y][c.x] = 'A';
            else {
                char sprite = 'o';
                if (c.dir == NORTH) sprite = '^'; else if (c.dir == SOUTH) sprite = 'v';
                else if (c.dir == EAST) sprite = '>'; else if (c.dir == WEST) sprite = '<';
                displayGrid[c.y][c.x] = sprite;
            }
        }
    }

    auto drawTimer = [&](int x, int y, TrafficLight l) {
        int val = (l.state == GREEN) ? l.timer : l.waitTime;
        string s = to_string(val);
        if (x < WIDTH - 1 && y < HEIGHT) {
            displayGrid[y][x] = s[0]; 
            if (s.length() > 1) displayGrid[y][x+1] = s[1]; 
        }
    };
    displayGrid[CY-2][CX1] = (lights1[0].state == GREEN ? 'G' : 'R'); drawTimer(CX1+4, CY-2, lights1[0]); 
    displayGrid[CY+2][CX1] = (lights1[1].state == GREEN ? 'G' : 'R'); drawTimer(CX1+4, CY+2, lights1[1]); 
    displayGrid[CY][CX1+6] = (lights1[2].state == GREEN ? 'G' : 'R'); drawTimer(CX1+8, CY, lights1[2]); 
    displayGrid[CY][CX1-6] = (lights1[3].state == GREEN ? 'G' : 'R'); drawTimer(CX1-9, CY, lights1[3]); 
    
    displayGrid[CY-2][CX2] = (lights2[0].state == GREEN ? 'G' : 'R'); drawTimer(CX2+4, CY-2, lights2[0]); 
    displayGrid[CY+2][CX2] = (lights2[1].state == GREEN ? 'G' : 'R'); drawTimer(CX2+4, CY+2, lights2[1]); 
    displayGrid[CY][CX2+6] = (lights2[2].state == GREEN ? 'G' : 'R'); drawTimer(CX2+8, CY, lights2[2]); 
    displayGrid[CY][CX2-6] = (lights2[3].state == GREEN ? 'G' : 'R'); drawTimer(CX2-9, CY, lights2[3]); 

    string buffer = "";
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            char ch = displayGrid[y][x];
            if (ch == 'A') buffer += AMB_C + "A" + RESET; 
            else if (ch == '|' || ch == '-') buffer += GRAY_C + string(1, ch) + RESET;
            else if (ch == 'R') buffer += RED_C + "R" + RESET;
            else if (ch == 'G') buffer += GREEN_C + "G" + RESET;
            else if (ch == '^' || ch == 'v' || ch == '<' || ch == '>') buffer += YELLOW_C + string(1, ch) + RESET;
            else if (isdigit(ch)) buffer += "\033[1;36m" + string(1, ch) + RESET; 
            else buffer += ch;
        }
        buffer += "\n";
    }
    cout << buffer;
    
    cout << endl;
}

int main() {
    srand(time(0));
    hideCursor();
    cout << "\033[2J"; 
    
    lights1[0].state = RED; lights1[1].state = RED; lights1[2].state = GREEN; lights1[3].state = RED; lights1[2].timer = 10;
    lights2[0].state = RED; lights2[1].state = GREEN; lights2[2].state = RED; lights2[3].state = RED; lights2[1].timer = 8;

    while (true) {
        spawnCar();
        updateSignals(); 
        moveCars();
        draw();
        usleep(900000); 
    }
    return 0;
}