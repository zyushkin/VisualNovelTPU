#include "menu.h"

#include "ui.h"

Menu::Menu(const sf::Font& font, std::string title, std::vector<std::string> items)
    : font(font), title(std::move(title)), items(std::move(items))
{
}

void Menu::setItems(std::vector<std::string> newItems)
{
    items = std::move(newItems);
    if (selectedIndex >= static_cast<int>(items.size()))
        selectedIndex = 0;
}

sf::Text Menu::makeItem(std::size_t index) const
{
    sf::Text text(font, fromUtf8(items[index]), 36);
    centerAt(text, {640.f, 240.f + 70.f * index});
    return text;
}

void Menu::draw(sf::RenderWindow& window) const
{
    sf::Text header(font, fromUtf8(title), 48);
    centerAt(header, {640.f, 110.f});
    header.setFillColor(sf::Color::Cyan);

    window.draw(header);

    for (std::size_t i = 0; i < items.size(); ++i)
    {
        sf::Text text = makeItem(i);

        if (static_cast<int>(i) == selectedIndex)
            text.setFillColor(sf::Color::Yellow);
        else
            text.setFillColor(sf::Color::White);

        window.draw(text);
    }
}

void Menu::moveUp()
{
    if (selectedIndex > 0)
        selectedIndex--;
}

void Menu::moveDown()
{
    if (selectedIndex < static_cast<int>(items.size()) - 1)
        selectedIndex++;
}

void Menu::select(int index)
{
    if (index >= 0 && index < static_cast<int>(items.size()))
        selectedIndex = index;
}

int Menu::itemAt(sf::Vector2f point) const
{
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        if (makeItem(i).getGlobalBounds().contains(point))
            return static_cast<int>(i);
    }
    return -1;
}

int Menu::getSelectedIndex() const
{
    return selectedIndex;
}
