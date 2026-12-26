#pragma once

#include <SFML/Graphics.hpp>
#include <vector>
#include <string>

class Menu
{
private:
    const sf::Font& font;

    std::string title;
    std::vector<std::string> items;

    int selectedIndex = 0;

    sf::Text makeItem(std::size_t index) const;

public:
    Menu(const sf::Font& font, std::string title, std::vector<std::string> items = {});

    void setItems(std::vector<std::string> newItems);

    void draw(sf::RenderWindow& window) const;

    void moveUp();
    void moveDown();
    void select(int index);

    // Номер пункта под точкой или -1
    int itemAt(sf::Vector2f point) const;

    int getSelectedIndex() const;
};
