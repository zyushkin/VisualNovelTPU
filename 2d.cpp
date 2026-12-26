#include "2d.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iostream>

#include "ui.h"

namespace
{
const sf::Vector2f SCREEN(1280.f, 720.f);

bool isLetter(char c)
{
    return std::isalpha(static_cast<unsigned char>(c)) != 0;
}
}

TPUGameModule::TPUGameModule(const sf::Font& font)
    : font(font)
{
    player.setRadius(14.f);
    player.setFillColor(sf::Color(52, 152, 219));
    player.setOutlineThickness(2);
    player.setOutlineColor(sf::Color::White);
    player.setOrigin({14.f, 14.f});
}

bool TPUGameModule::init() {
    struct BldgDef { std::string name, folder; int floors; };
    const std::vector<BldgDef> defs = {
        {"Общежитие №14", "dorm14", 5},
        {"19-й корпус", "bldg19", 5},
        {"3-й корпус", "bldg3", 3}
    };

    bool allLoaded = true;
    buildings.clear();
    for (const auto& d : defs) {
        Building b;
        b.name = d.name;
        b.folder = d.folder;
        b.floorCount = d.floors;
        for (int i = 0; i < d.floors; ++i) {
            const std::string path = "assets/maps/" + d.folder + "/floor" + std::to_string(i) + ".txt";
            if (!std::ifstream(path)) {
                std::cerr << "Нет файла карты: " << path << std::endl;
                allLoaded = false;
            }
            b.floors.push_back(loadFloorFromFile(path, i, d.folder));
        }
        buildings.push_back(b);
    }

    reset();
    return allLoaded;
}

void TPUGameModule::reset() {
    currentBuildingIdx = 0;
    currentFloorIdx = 0;
    target.reset();
    targetReached = false;
    isDialogueActive = false;
    showFloorMenu = false;
    showBuildingMenu = false;
    releaseKeys();
    for (auto& b : buildings)
        for (auto& f : b.floors)
            for (auto& d : f.doors) { d.isOpen = false; d.openProgress = 0.f; }

    placePlayer({20, 8}); // коридор первого этажа общежития
}

FloorData TPUGameModule::loadFloorFromFile(const std::string& path, int floorIdx, const std::string& folder) {
    FloorData fd;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) fd.map.push_back(line);
    }
    if (fd.map.empty())
        fd.map = {"##########", "#        #", "##########"};

    fd.height = static_cast<int>(fd.map.size());
    for (const auto& row : fd.map)
        fd.width = std::max(fd.width, static_cast<int>(row.size()));

    for (int y = 0; y < fd.height; ++y) {
        std::string& row = fd.map[y];
        row.resize(fd.width, '#');

        for (int x = 0; x < fd.width; ++x) {
            // Две буквы и больше подряд (возможно, с пробелом) - это название комнаты,
            // а не двери, лестницы и выходы
            if (isLetter(row[x])) {
                int end = x + 1;
                while (end < fd.width && (isLetter(row[end])
                        || (row[end] == ' ' && end + 1 < fd.width && isLetter(row[end + 1]))))
                    ++end;

                if (end - x > 1) {
                    fd.labels.push_back({row.substr(x, end - x), x, y});
                    std::fill(row.begin() + x, row.begin() + end, '.');
                    x = end - 1;
                    continue;
                }
            }

            if (row[x] == 'D') fd.doors.push_back({x, y});
            if (row[x] == 'S') fd.stairsPositions.push_back({x, y});
            if (row[x] == 'E') fd.exitPositions.push_back({x, y});
            if (row[x] == 'N') {
                NPC n;
                n.gridX = x;
                n.gridY = y;
                n.name = "Студент";
                n.id = "dialog_" + folder + "_" + std::to_string(floorIdx) + "_" + std::to_string(x);
                fd.npcs.push_back(n);
            }
        }
    }
    return fd;
}

sf::Vector2f TPUGameModule::tileCenter(sf::Vector2i tile) const {
    return {tile.x * TILE_SIZE + TILE_SIZE / 2.f, tile.y * TILE_SIZE + TILE_SIZE / 2.f};
}

void TPUGameModule::placePlayer(sf::Vector2i tile) {
    player.setPosition(tileCenter(tile));
}

int TPUGameModule::buildingIndex(const std::string& folder) const {
    for (std::size_t i = 0; i < buildings.size(); ++i)
        if (buildings[i].folder == folder) return static_cast<int>(i);
    return -1;
}

bool TPUGameModule::isValidLocation(const MapLocation& location) const {
    const int b = buildingIndex(location.building);
    if (b < 0 || location.floor < 0 || location.floor >= buildings[b].floorCount)
        return false;
    if (!location.tile)
        return true;

    const auto& f = buildings[b].floors[location.floor];
    const sf::Vector2i t = *location.tile;
    return t.x >= 0 && t.y >= 0 && t.x < f.width && t.y < f.height && f.map[t.y][t.x] != '#';
}

void TPUGameModule::setTarget(const MapLocation& location) {
    target = location;
    targetReached = false;
    checkArrival();
}

bool TPUGameModule::takeTargetReached() {
    if (!targetReached) return false;
    targetReached = false;
    target.reset();
    return true;
}

bool TPUGameModule::isOnTargetFloor() const {
    return target
        && buildings[currentBuildingIdx].folder == target->building
        && currentFloorIdx == target->floor;
}

// Цель без клетки считается достигнутой, как только игрок оказался на нужном этаже
void TPUGameModule::checkArrival() {
    if (isOnTargetFloor() && !target->tile)
        targetReached = true;
}

float TPUGameModule::distanceTo(int gridX, int gridY) const {
    const sf::Vector2f d = player.getPosition() - tileCenter({gridX, gridY});
    return std::hypot(d.x, d.y);
}

bool TPUGameModule::isNear(int gridX, int gridY) const {
    return distanceTo(gridX, gridY) < INTERACT_RANGE;
}

int TPUGameModule::nearestDoor() const {
    const auto& doors = buildings[currentBuildingIdx].floors[currentFloorIdx].doors;
    int result = -1;
    float best = INTERACT_RANGE;
    for (std::size_t i = 0; i < doors.size(); ++i) {
        const float dist = distanceTo(doors[i].gridX, doors[i].gridY);
        if (dist < best) { best = dist; result = static_cast<int>(i); }
    }
    return result;
}

TPUGameModule::Action TPUGameModule::availableAction() const {
    const auto& fd = buildings[currentBuildingIdx].floors[currentFloorIdx];

    if (isOnTargetFloor() && target->tile && isNear(target->tile->x, target->tile->y))
        return Action::Story;

    const sf::Vector2f pos = player.getPosition();
    const int gx = static_cast<int>(pos.x / TILE_SIZE);
    const int gy = static_cast<int>(pos.y / TILE_SIZE);
    if (gy >= 0 && gy < fd.height && gx >= 0 && gx < fd.width) {
        if (fd.map[gy][gx] == 'S') return Action::Stairs;
        if (fd.map[gy][gx] == 'E') return Action::Exit;
    }

    // Из двери и студента выбираем того, кто ближе
    float npcDistance = INTERACT_RANGE;
    for (const auto& npc : fd.npcs)
        npcDistance = std::min(npcDistance, distanceTo(npc.gridX, npc.gridY));

    const int door = nearestDoor();
    if (door >= 0 && distanceTo(fd.doors[door].gridX, fd.doors[door].gridY) < npcDistance)
        return Action::Door;
    if (npcDistance < INTERACT_RANGE)
        return Action::Talk;

    return Action::None;
}

void TPUGameModule::interact() {
    auto& fd = buildings[currentBuildingIdx].floors[currentFloorIdx];

    switch (availableAction()) {
        case Action::Story:
            targetReached = true;
            break;
        case Action::Stairs:
            showFloorMenu = true;
            selectedOption = currentFloorIdx;
            break;
        case Action::Exit:
            showBuildingMenu = true;
            selectedOption = currentBuildingIdx;
            break;
        case Action::Talk:
            startDialogue();
            break;
        case Action::Door: {
            Door& d = fd.doors[nearestDoor()];
            d.isOpen = !d.isOpen;
            break;
        }
        case Action::None:
            break;
    }
}

void TPUGameModule::startDialogue() {
    isDialogueActive = true;
    currentSpeakerName = "Студент";
    currentDialogueText = "Привет! Это " + buildings[currentBuildingIdx].name + ".\nУдачи на парах!";
}

void TPUGameModule::confirmMenu() {
    const bool floorMenu = showFloorMenu;
    const int max = floorMenu ? buildings[currentBuildingIdx].floorCount
                              : static_cast<int>(buildings.size());
    showFloorMenu = false;
    showBuildingMenu = false;
    if (selectedOption >= max) return; // "Отмена"

    sf::Vector2i spawn(2, 2);
    if (floorMenu) {
        currentFloorIdx = selectedOption;
        // Выходим на той же лестнице, по которой поднимались
        const auto& stairs = buildings[currentBuildingIdx].floors[currentFloorIdx].stairsPositions;
        float best = -1.f;
        for (const auto& s : stairs) {
            const sf::Vector2f d = tileCenter(s) - player.getPosition();
            const float dist = std::hypot(d.x, d.y);
            if (best < 0.f || dist < best) { best = dist; spawn = s; }
        }
    } else {
        currentBuildingIdx = selectedOption;
        currentFloorIdx = 0;
        const auto& f = buildings[currentBuildingIdx].floors[currentFloorIdx];
        if (!f.exitPositions.empty()) spawn = f.exitPositions[0];
    }

    placePlayer(spawn);
    releaseKeys();
    checkArrival();
}

bool TPUGameModule::closeOverlay() {
    const bool wasOpen = isDialogueActive || showFloorMenu || showBuildingMenu;
    isDialogueActive = false;
    showFloorMenu = false;
    showBuildingMenu = false;
    return wasOpen;
}

void TPUGameModule::releaseKeys() {
    heldKeys.clear();
}

void TPUGameModule::handleEvent(const sf::Event& event) {
    using Scan = sf::Keyboard::Scan;

    // Ходим по событиям, а не через isKeyPressed: на macOS ему нужно особое разрешение.
    // Scancode не зависит от раскладки, поэтому WASD работает и при русской.
    if (const auto* released = event.getIf<sf::Event::KeyReleased>()) {
        heldKeys.erase(released->scancode);
        return;
    }
    if (event.is<sf::Event::FocusLost>()) {
        releaseKeys();
        return;
    }

    const auto* key = event.getIf<sf::Event::KeyPressed>();
    if (!key) return;
    heldKeys.insert(key->scancode);

    const bool confirm = key->scancode == Scan::Enter || key->scancode == Scan::NumpadEnter
        || key->scancode == Scan::Space || key->scancode == Scan::E;

    if (isDialogueActive) {
        if (confirm) isDialogueActive = false;
        return;
    }

    if (showFloorMenu || showBuildingMenu) {
        const int count = 1 + (showFloorMenu ? buildings[currentBuildingIdx].floorCount
                                             : static_cast<int>(buildings.size()));
        if (key->scancode == Scan::Up || key->scancode == Scan::W)
            selectedOption = (selectedOption - 1 + count) % count;
        if (key->scancode == Scan::Down || key->scancode == Scan::S)
            selectedOption = (selectedOption + 1) % count;
        if (confirm) confirmMenu();
        return;
    }

    if (confirm) interact();
}

void TPUGameModule::resolveCollisions() {
    const auto& fd = buildings[currentBuildingIdx].floors[currentFloorIdx];
    const float r = player.getRadius();

    for (int y = 0; y < fd.height; ++y) {
        for (int x = 0; x < fd.width; ++x) {
            bool solid = (fd.map[y][x] == '#');
            if (fd.map[y][x] == 'D') {
                for (const auto& d : fd.doors)
                    if (d.gridX == x && d.gridY == y && d.openProgress < 0.5f) solid = true;
            }
            if (!solid) continue;

            const sf::Vector2f pos = player.getPosition();
            const sf::Vector2f closest(std::clamp(pos.x, x * TILE_SIZE, (x + 1) * TILE_SIZE),
                                       std::clamp(pos.y, y * TILE_SIZE, (y + 1) * TILE_SIZE));
            const sf::Vector2f diff = pos - closest;
            const float dist = std::hypot(diff.x, diff.y);
            if (dist < r && dist > 0.001f) player.move(diff / dist * (r - dist));
        }
    }
}

void TPUGameModule::move(sf::Vector2f direction, float dt) {
    if (isDialogueActive || showFloorMenu || showBuildingMenu) return;

    const float length = std::hypot(direction.x, direction.y);
    if (length == 0.f) return;
    player.move(direction / length * PLAYER_SPEED * dt);
    resolveCollisions();
}

void TPUGameModule::update(float dt) {
    if (isDialogueActive || showFloorMenu || showBuildingMenu) return;

    auto& fd = buildings[currentBuildingIdx].floors[currentFloorIdx];
    for (auto& d : fd.doors) {
        const float goal = d.isOpen ? 1.0f : 0.0f;
        d.openProgress += (goal - d.openProgress) * std::min(1.f, dt * 5.f);
    }

    using Scan = sf::Keyboard::Scan;
    auto held = [this](Scan a, Scan b) { return heldKeys.count(a) != 0 || heldKeys.count(b) != 0; };

    sf::Vector2f m(0.f, 0.f);
    if (held(Scan::W, Scan::Up)) m.y -= 1;
    if (held(Scan::S, Scan::Down)) m.y += 1;
    if (held(Scan::A, Scan::Left)) m.x -= 1;
    if (held(Scan::D, Scan::Right)) m.x += 1;
    move(m, dt);
}

// Куда идти прямо сейчас: к цели, к лестнице или к выходу из корпуса
std::optional<sf::Vector2i> TPUGameModule::waypoint() const {
    if (!target) return std::nullopt;
    const auto& fd = buildings[currentBuildingIdx].floors[currentFloorIdx];

    if (isOnTargetFloor()) return target->tile;

    const bool sameBuilding = buildings[currentBuildingIdx].folder == target->building;
    const auto& points = (!sameBuilding && currentFloorIdx == 0) ? fd.exitPositions
                                                                 : fd.stairsPositions;
    std::optional<sf::Vector2i> nearest;
    float best = 0.f;
    for (const auto& p : points) {
        const sf::Vector2f d = tileCenter(p) - player.getPosition();
        const float dist = std::hypot(d.x, d.y);
        if (!nearest || dist < best) { nearest = p; best = dist; }
    }
    return nearest;
}

void TPUGameModule::draw(sf::RenderWindow& window) {
    const auto& fd = buildings[currentBuildingIdx].floors[currentFloorIdx];

    sf::View camera = letterboxView(SCREEN, window.getSize());
    camera.setCenter(player.getPosition());
    window.setView(camera);

    sf::RectangleShape box({TILE_SIZE, TILE_SIZE});
    for (int y = 0; y < fd.height; ++y) {
        for (int x = 0; x < fd.width; ++x) {
            box.setPosition({x * TILE_SIZE, y * TILE_SIZE});
            const char t = fd.map[y][x];
            if (t == '#') box.setFillColor(sf::Color(44, 62, 80));
            else if (t == 'S') box.setFillColor(sf::Color(230, 126, 34));
            else if (t == 'E') box.setFillColor(sf::Color(192, 57, 43));
            else box.setFillColor(sf::Color(30, 30, 30));
            window.draw(box);
        }
    }

    auto caption = [&](const sf::String& str, sf::Vector2f center, unsigned int size, sf::Color color) {
        sf::Text text(font, str, size);
        text.setFillColor(color);
        centerAt(text, center);
        window.draw(text);
    };

    for (const auto& label : fd.labels) {
        const float middle = (label.gridX + label.text.size() / 2.f) * TILE_SIZE;
        caption(label.text, {middle, label.gridY * TILE_SIZE + TILE_SIZE / 2.f}, 20,
            sf::Color(150, 160, 180));
    }
    for (const auto& s : fd.stairsPositions)
        caption(fromUtf8("Лестница"), tileCenter(s) - sf::Vector2f(0.f, 30.f), 16, sf::Color(230, 160, 90));
    for (const auto& e : fd.exitPositions)
        caption(fromUtf8("Выход"), tileCenter(e) - sf::Vector2f(0.f, 30.f), 16, sf::Color(230, 120, 110));

    const bool showTarget = isOnTargetFloor() && target->tile;

    sf::CircleShape nSh(14.f);
    nSh.setOrigin({14.f, 14.f});
    nSh.setFillColor(sf::Color(46, 204, 113));
    for (const auto& n : fd.npcs) {
        if (showTarget && sf::Vector2i(n.gridX, n.gridY) == *target->tile) continue;
        nSh.setPosition(tileCenter({n.gridX, n.gridY}));
        window.draw(nSh);
    }

    box.setFillColor(sf::Color(241, 196, 15));
    for (const auto& d : fd.doors) {
        box.setSize({TILE_SIZE * (1.0f - d.openProgress), TILE_SIZE});
        box.setPosition({d.gridX * TILE_SIZE, d.gridY * TILE_SIZE});
        window.draw(box);
    }

    if (showTarget) {
        const sf::Vector2f center = tileCenter(*target->tile);
        sf::CircleShape marker(17.f);
        marker.setOrigin({17.f, 17.f});
        marker.setPosition(center);
        marker.setFillColor(sf::Color(255, 215, 0));
        marker.setOutlineThickness(3);
        marker.setOutlineColor(sf::Color::White);
        window.draw(marker);
        caption("!", center, 28, sf::Color::Black);
    }

    window.draw(player);
    drawArrow(window);
    drawUI(window);
}

void TPUGameModule::drawArrow(sf::RenderWindow& window) {
    const auto point = waypoint();
    if (!point) return;

    const sf::Vector2f d = tileCenter(*point) - player.getPosition();
    if (std::hypot(d.x, d.y) < 60.f) return;

    sf::ConvexShape arrow(3);
    arrow.setPoint(0, {16.f, 0.f});
    arrow.setPoint(1, {-4.f, -10.f});
    arrow.setPoint(2, {-4.f, 10.f});
    arrow.setFillColor(sf::Color(255, 215, 0));
    const float angle = std::atan2(d.y, d.x);
    arrow.setRotation(sf::radians(angle));
    arrow.setPosition(player.getPosition() + sf::Vector2f(std::cos(angle), std::sin(angle)) * 30.f);
    window.draw(arrow);
}

void TPUGameModule::drawUI(sf::RenderWindow& window) {
    window.setView(letterboxView(SCREEN, window.getSize()));
    const auto& building = buildings[currentBuildingIdx];

    auto label = [&](const sf::String& str, sf::Vector2f pos, unsigned int size, sf::Color color) {
        sf::Text text(font, str, size);
        text.setPosition(pos);
        text.setFillColor(color);
        text.setOutlineColor(sf::Color::Black);
        text.setOutlineThickness(2);
        window.draw(text);
    };

    sf::RectangleShape backing({SCREEN.x, target ? 88.f : 52.f});
    backing.setFillColor(sf::Color(0, 0, 0, 170));
    window.draw(backing);

    label(fromUtf8(building.name + " — этаж " + std::to_string(currentFloorIdx + 1)),
        {20.f, 16.f}, 22, sf::Color::White);

    if (target) {
        const int b = buildingIndex(target->building);
        const std::string where = b < 0 ? "" :
            " (" + buildings[b].name + ", этаж " + std::to_string(target->floor + 1) + ")";
        label(fromUtf8("Цель: " + target->objective + where), {20.f, 50.f}, 22, sf::Color(255, 215, 0));
    }

    label(fromUtf8("WASD / стрелки — идти    E — действие    Esc — меню"),
        {20.f, SCREEN.y - 34.f}, 18, sf::Color(190, 190, 190));

    if (!isDialogueActive && !showFloorMenu && !showBuildingMenu) {
        std::string hint;
        switch (availableAction()) {
            case Action::Story:  hint = "E — начать разговор"; break;
            case Action::Stairs: hint = "E — пойти по лестнице"; break;
            case Action::Exit:   hint = "E — выйти из корпуса"; break;
            case Action::Talk:   hint = "E — поговорить"; break;
            case Action::Door:   hint = "E — открыть или закрыть дверь"; break;
            case Action::None:   break;
        }
        if (!hint.empty()) {
            sf::Text text(font, fromUtf8(hint), 22);
            text.setOutlineColor(sf::Color::Black);
            text.setOutlineThickness(2);
            centerAt(text, {SCREEN.x / 2.f, SCREEN.y - 80.f});
            window.draw(text);
        }
    }

    if (isDialogueActive) {
        sf::RectangleShape db({SCREEN.x - 40.f, 140.f});
        db.setFillColor(sf::Color(0, 0, 0, 230));
        db.setOutlineThickness(2);
        db.setPosition({20.f, SCREEN.y - 160.f});
        window.draw(db);

        label(fromUtf8(currentSpeakerName), {40.f, SCREEN.y - 150.f}, 20, sf::Color::Green);
        label(fromUtf8(currentDialogueText), {40.f, SCREEN.y - 118.f}, 18, sf::Color::White);
        label(fromUtf8("Пробел — закрыть"), {SCREEN.x - 220.f, SCREEN.y - 52.f}, 16,
            sf::Color(170, 170, 170));
    }

    if (showFloorMenu || showBuildingMenu) {
        sf::RectangleShape mb({360.f, 320.f});
        mb.setFillColor(sf::Color(0, 0, 0, 240));
        mb.setOutlineThickness(2);
        mb.setOutlineColor(sf::Color(150, 150, 200));
        mb.setPosition({SCREEN.x / 2.f - 180.f, SCREEN.y / 2.f - 160.f});
        window.draw(mb);

        label(fromUtf8(showFloorMenu ? "Выберите этаж:" : "Куда пойти?"),
            mb.getPosition() + sf::Vector2f(24.f, 20.f), 24, sf::Color::White);

        const int max = showFloorMenu ? building.floorCount : static_cast<int>(buildings.size());
        for (int i = 0; i <= max; ++i) {
            const std::string s = (i == max) ? "Отмена"
                : (showFloorMenu ? "Этаж " + std::to_string(i + 1) : buildings[i].name);
            label(fromUtf8(s), mb.getPosition() + sf::Vector2f(44.f, 74.f + i * 36.f), 20,
                selectedOption == i ? sf::Color::Yellow : sf::Color::White);
        }
    }
}
