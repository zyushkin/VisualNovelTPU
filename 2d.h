#ifndef TPU_2D_H
#define TPU_2D_H

#include <SFML/Graphics.hpp>

#include <optional>
#include <set>
#include <string>
#include <vector>

#include "MapLocation.h"

struct Door {
    int gridX, gridY;
    bool isOpen = false;
    float openProgress = 0.0f;
};

struct NPC {
    int gridX, gridY;
    std::string id;
    std::string name;
};

// Подпись комнаты, написанная прямо в файле карты ("LIBRARY", "CANTEEN"...)
struct MapLabel {
    std::string text;
    int gridX, gridY;
};

struct FloorData {
    std::vector<std::string> map;
    std::vector<Door> doors;
    std::vector<NPC> npcs;
    std::vector<MapLabel> labels;
    std::vector<sf::Vector2i> stairsPositions;
    std::vector<sf::Vector2i> exitPositions;
    int width = 0;
    int height = 0;
};

struct Building {
    std::string name;
    std::string folder;
    int floorCount;
    std::vector<FloorData> floors;
};

class TPUGameModule {
public:
    explicit TPUGameModule(const sf::Font& font);
    bool init();      // загружает карты; false, если какого-то файла нет
    void reset();     // новая игра: двери закрыты, игрок в общежитии
    void handleEvent(const sf::Event& event);
    void update(float dt);
    void draw(sf::RenderWindow& window);

    // Шаг игрока в указанном направлении с учётом стен и дверей
    void move(sf::Vector2f direction, float dt);

    bool isValidLocation(const MapLocation& location) const;
    void setTarget(const MapLocation& location);
    bool takeTargetReached(); // true один раз, когда игрок дошёл до цели

    bool closeOverlay();      // закрыть меню этажей или реплику NPC
    void releaseKeys();       // забыть зажатые клавиши (при уходе с карты)

private:
    enum class Action { None, Story, Stairs, Exit, Talk, Door };

    FloorData loadFloorFromFile(const std::string& path, int floorIdx, const std::string& folder);
    void resolveCollisions();
    void interact();
    void drawUI(sf::RenderWindow& window);
    void drawArrow(sf::RenderWindow& window);
    void startDialogue();
    void confirmMenu();
    void checkArrival();
    void placePlayer(sf::Vector2i tile);

    bool isOnTargetFloor() const;
    bool isNear(int gridX, int gridY) const;
    float distanceTo(int gridX, int gridY) const;
    int nearestDoor() const; // номер двери в пределах досягаемости или -1
    Action availableAction() const;
    std::optional<sf::Vector2i> waypoint() const;
    sf::Vector2f tileCenter(sf::Vector2i tile) const;
    int buildingIndex(const std::string& folder) const;

    bool isDialogueActive = false;
    std::string currentDialogueText;
    std::string currentSpeakerName;

    std::vector<Building> buildings;
    int currentBuildingIdx = 0;
    int currentFloorIdx = 0;

    std::optional<MapLocation> target;
    bool targetReached = false;

    sf::CircleShape player;
    const sf::Font& font;
    std::set<sf::Keyboard::Scancode> heldKeys;

    bool showFloorMenu = false;
    bool showBuildingMenu = false;
    int selectedOption = 0;

    const float TILE_SIZE = 40.0f;
    const float PLAYER_SPEED = 220.0f;
    const float INTERACT_RANGE = 70.0f;
};

#endif
