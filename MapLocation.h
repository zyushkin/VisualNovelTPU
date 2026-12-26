#pragma once

#include <SFML/System/Vector2.hpp>

#include <optional>
#include <string>

// Место на карте, где должен начаться диалог (поле "location" в dialogue.json).
// Общая часть для диалогов и 2D-карты.
struct MapLocation
{
    std::string building;             // папка в assets/maps: dorm14, bldg19, bldg3
    int floor = 0;                    // номер файла floorN.txt (в игре это этаж N + 1)
    std::optional<sf::Vector2i> tile; // клетка с меткой; если её нет, диалог начнётся по приходе на этаж
    std::string objective;            // что написать игроку
};
