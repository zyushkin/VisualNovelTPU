#pragma once

#include <SFML/Graphics.hpp>

#include <string>

// Мелочи, общие для всех экранов.

// Исходники и dialogue.json сохранены в UTF-8
inline sf::String fromUtf8(const std::string& str)
{
    return sf::String::fromUtf8(str.begin(), str.end());
}

// Вид с постоянным «виртуальным» разрешением: картинка растягивается под окно
// без искажения пропорций, лишнее место остаётся чёрным.
inline sf::View letterboxView(sf::Vector2f size, sf::Vector2u windowSize)
{
    sf::View view(sf::FloatRect({0.f, 0.f}, size));
    if (windowSize.x == 0 || windowSize.y == 0)
        return view;

    const float windowRatio = static_cast<float>(windowSize.x) / static_cast<float>(windowSize.y);
    const float viewRatio = size.x / size.y;

    sf::FloatRect viewport({0.f, 0.f}, {1.f, 1.f});
    if (windowRatio > viewRatio)
    {
        viewport.size.x = viewRatio / windowRatio;
        viewport.position.x = (1.f - viewport.size.x) / 2.f;
    }
    else
    {
        viewport.size.y = windowRatio / viewRatio;
        viewport.position.y = (1.f - viewport.size.y) / 2.f;
    }
    view.setViewport(viewport);
    return view;
}

// Переносит строку по словам, чтобы она не выходила за maxWidth
inline sf::String wrapText(const sf::String& source, const sf::Font& font,
    unsigned int characterSize, float maxWidth)
{
    sf::Text measure(font, "", characterSize);
    sf::String result;
    sf::String line;
    sf::String word;

    auto flushWord = [&]()
    {
        if (word.isEmpty())
            return;

        sf::String candidate = line;
        if (!candidate.isEmpty())
            candidate += sf::String(U' ');
        candidate += word;

        measure.setString(candidate);
        if (!line.isEmpty() && measure.getLocalBounds().size.x > maxWidth)
        {
            result += line;
            result += sf::String(U'\n');
            line = word;
        }
        else
        {
            line = candidate;
        }
        word.clear();
    };

    for (const char32_t symbol : source)
    {
        if (symbol == U' ')
        {
            flushWord();
        }
        else if (symbol == U'\n')
        {
            flushWord();
            result += line;
            result += sf::String(U'\n');
            line.clear();
        }
        else
        {
            word += sf::String(symbol);
        }
    }
    flushWord();
    result += line;
    return result;
}

// Ставит центр текста в точку center
inline void centerAt(sf::Text& text, sf::Vector2f center)
{
    const sf::FloatRect bounds = text.getLocalBounds();
    text.setOrigin({static_cast<float>(static_cast<int>(bounds.position.x + bounds.size.x / 2.f)),
                    static_cast<float>(static_cast<int>(bounds.position.y + bounds.size.y / 2.f))});
    text.setPosition(center);
}
