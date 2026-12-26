#include "game.h"

#include <algorithm>
#include <iostream>
#include <sstream>
#include <stdexcept>

#include "ui.h"

namespace
{
const sf::Vector2f SCREEN(1280.f, 720.f);

struct TextSpeed
{
    const char* name;
    float secondsPerChar;
};

const TextSpeed TEXT_SPEEDS[] = {
    {"медленно", 0.06f},
    {"обычно", 0.03f},
    {"быстро", 0.012f},
    {"мгновенно", 0.f}
};
constexpr int TEXT_SPEED_COUNT = 4;

const char* const TITLE = "Anime Girl at TPU";
}

Game::Game()
    : uiFont("assets/fonts/arial.ttf"),
      storyFont("Lora-VariableFont_wght.ttf"),
      menu(uiFont, TITLE),
      settings(uiFont, "Настройки"),
      dialogue(storyFont),
      map(uiFont)
{
    if (!dialogue.loadFromFile("dialogue.json"))
        throw std::runtime_error("Не удалось загрузить dialogue.json");

    if (!map.init())
        std::cerr << "Предупреждение: часть карт не загрузилась" << std::endl;

    for (const auto& [id, data] : dialogue.dialogs())
    {
        if (data.location && !map.isValidLocation(*data.location))
            std::cerr << "Предупреждение: у диалога " << id << " неверное место на карте" << std::endl;
    }

    window.create(
        sf::VideoMode({1280, 720}),
        TITLE
    );

    window.setFramerateLimit(60);
    window.setKeyRepeatEnabled(false);

    dialogue.setTextSpeed(TEXT_SPEEDS[textSpeedIndex].secondsPerChar);
    refreshMainMenu();
    refreshSettings();
}

void Game::run()
{
    sf::Clock clock;

    while (window.isOpen())
    {
        processEvents();
        // Ограничиваем шаг, чтобы после зависания окна игрок не прошёл сквозь стену
        update(std::min(clock.restart().asSeconds(), 0.05f));
        render();
    }
}

void Game::processEvents()
{
    while (const std::optional event = window.pollEvent())
    {
        handleEvent(*event);
    }
}

void Game::handleEvent(const sf::Event& event)
{
    // Закрытие окна
    if (event.is<sf::Event::Closed>())
    {
        window.close();
        return;
    }

    const auto* key = event.getIf<sf::Event::KeyPressed>();
    const bool escape = key && key->scancode == sf::Keyboard::Scan::Escape;
    const bool confirm = key && (key->scancode == sf::Keyboard::Scan::Enter
        || key->scancode == sf::Keyboard::Scan::NumpadEnter
        || key->scancode == sf::Keyboard::Scan::Space);
    const auto* mouse = event.getIf<sf::Event::MouseButtonPressed>();
    const bool leftClick = mouse && mouse->button == sf::Mouse::Button::Left;

    // M - включить или выключить звук в любой момент
    if (key && key->scancode == sf::Keyboard::Scan::M)
    {
        dialogue.setSoundEnabled(!dialogue.isSoundEnabled());
        refreshSettings();
        return;
    }

    switch (currentState)
    {
        case GameState::MainMenu:
            if (escape && gameInProgress)
                activateMainMenu(0); // "Продолжить"
            else
                handleMenu(event, menu);
            break;

        case GameState::Settings:
            if (escape)
                currentState = GameState::MainMenu;
            else
                handleMenu(event, settings);
            break;

        case GameState::About:
        case GameState::Ending:
            if (escape || confirm || leftClick)
                currentState = GameState::MainMenu;
            break;

        case GameState::Dialogue:
            if (escape)
            {
                if (!dialogue.closeHistory())
                    openMenu();
                break;
            }
            dialogue.handleEvent(event, window);
            applyTransition();
            break;

        case GameState::Map:
            if (escape)
            {
                if (!map.closeOverlay())
                    openMenu();
                break;
            }
            map.handleEvent(event);
            checkMapTarget();
            break;
    }
}

void Game::handleMenu(const sf::Event& event, Menu& activeMenu)
{
    const bool mainMenu = &activeMenu == &menu;
    auto activate = [&](int index)
    {
        if (mainMenu)
            activateMainMenu(index);
        else
            activateSettings(index);
    };

    if (const auto* key = event.getIf<sf::Event::KeyPressed>())
    {
        using Scan = sf::Keyboard::Scan;

        // Вверх
        if (key->scancode == Scan::Up || key->scancode == Scan::W)
            activeMenu.moveUp();

        // Вниз
        if (key->scancode == Scan::Down || key->scancode == Scan::S)
            activeMenu.moveDown();

        // Enter
        if (key->scancode == Scan::Enter || key->scancode == Scan::NumpadEnter
            || key->scancode == Scan::Space)
            activate(activeMenu.getSelectedIndex());
    }

    const sf::View view = letterboxView(SCREEN, window.getSize());

    if (const auto* moved = event.getIf<sf::Event::MouseMoved>())
        activeMenu.select(activeMenu.itemAt(window.mapPixelToCoords(moved->position, view)));

    if (const auto* pressed = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (pressed->button == sf::Mouse::Button::Left)
        {
            const int index = activeMenu.itemAt(window.mapPixelToCoords(pressed->position, view));
            if (index >= 0)
            {
                activeMenu.select(index);
                activate(index);
            }
        }
    }
}

void Game::activateMainMenu(int index)
{
    // Пока игра идёт, сверху есть пункт "Продолжить"
    if (gameInProgress)
    {
        if (index == 0)
        {
            currentState = resumeState;
            return;
        }
        --index;
    }

    switch (index)
    {
        case 0:
            newGame();
            break;

        case 1:
            currentState = GameState::Settings;
            settings.select(0);
            break;

        case 2:
            currentState = GameState::About;
            break;

        case 3:
            window.close();
            break;
    }
}

void Game::activateSettings(int index)
{
    switch (index)
    {
        case 0:
            dialogue.setSoundEnabled(!dialogue.isSoundEnabled());
            break;

        case 1:
            textSpeedIndex = (textSpeedIndex + 1) % TEXT_SPEED_COUNT;
            dialogue.setTextSpeed(TEXT_SPEEDS[textSpeedIndex].secondsPerChar);
            break;

        case 2:
            currentState = GameState::MainMenu;
            break;
    }
    refreshSettings();
}

void Game::refreshMainMenu()
{
    std::vector<std::string> items = {"Новая игра", "Настройки", "Об игре", "Выход"};
    if (gameInProgress)
        items.insert(items.begin(), "Продолжить");
    menu.setItems(items);
    menu.select(0);
}

void Game::refreshSettings()
{
    settings.setItems({
        std::string("Звук: ") + (dialogue.isSoundEnabled() ? "включён" : "выключен"),
        std::string("Скорость текста: ") + TEXT_SPEEDS[textSpeedIndex].name,
        "Назад"
    });
}

void Game::newGame()
{
    dialogue.reset();
    map.reset();
    gameInProgress = true;
    refreshMainMenu();
    goToDialog(dialogue.startDialogId());
}

void Game::openMenu()
{
    resumeState = currentState;
    currentState = GameState::MainMenu;
    map.releaseKeys();
    menu.select(0);
}

// Если у диалога есть место на карте, сначала игрок должен туда дойти
void Game::goToDialog(const std::string& id)
{
    const MapLocation* place = dialogue.location(id);

    if (place && map.isValidLocation(*place))
    {
        pendingDialog = id;
        currentState = GameState::Map;
        map.releaseKeys();
        map.setTarget(*place);
        checkMapTarget();
    }
    else if (dialogue.loadDialogById(id))
    {
        currentState = GameState::Dialogue;
    }
    else
    {
        gameInProgress = false;
        refreshMainMenu();
        currentState = GameState::MainMenu;
    }
}

void Game::applyTransition()
{
    const auto transition = dialogue.takeTransition();
    if (!transition)
        return;

    if (transition->nextDialogId.empty())
    {
        gameInProgress = false;
        refreshMainMenu();
        currentState = GameState::Ending;
    }
    else
    {
        goToDialog(transition->nextDialogId);
    }
}

void Game::checkMapTarget()
{
    if (!map.takeTargetReached())
        return;

    map.releaseKeys();
    if (dialogue.loadDialogById(pendingDialog))
        currentState = GameState::Dialogue;
}

void Game::update(float dt)
{
    if (currentState == GameState::Dialogue)
    {
        dialogue.update(dt);
    }
    else if (currentState == GameState::Map)
    {
        map.update(dt);
    }
}

void Game::drawInfoScreen(const std::string& title, const std::string& body)
{
    sf::Text header(uiFont, fromUtf8(title), 48);
    centerAt(header, {SCREEN.x / 2.f, 110.f});
    header.setFillColor(sf::Color::Cyan);
    window.draw(header);

    // Каждую строку центрируем отдельно
    float y = 220.f;
    std::istringstream lines(body);
    for (std::string line; std::getline(lines, line); y += 36.f)
    {
        sf::Text text(uiFont, fromUtf8(line), 24);
        centerAt(text, {SCREEN.x / 2.f, y});
        window.draw(text);
    }
}

void Game::render()
{
    if (!window.isOpen())
        return;

    window.clear(sf::Color::Black);

    if (currentState == GameState::Dialogue)
    {
        dialogue.draw(window);
    }
    else if (currentState == GameState::Map)
    {
        map.draw(window);
    }
    else
    {
        window.setView(letterboxView(SCREEN, window.getSize()));

        sf::RectangleShape background(SCREEN);
        background.setFillColor(sf::Color(45, 45, 65));
        window.draw(background);

        switch (currentState)
        {
            case GameState::MainMenu:
                menu.draw(window);
                break;

            case GameState::Settings:
                settings.draw(window);
                break;

            case GameState::About:
                drawInfoScreen("Об игре",
                    "Визуальная новелла об одном учебном дне студентки ТПУ.\n"
                    "Сюжет идёт через диалоги и прогулки по кампусу.\n\n"
                    "Диалоги: клик, пробел или Enter - дальше, цифры - выбор\n"
                    "Карта: WASD или стрелки - идти, E - действие\n"
                    "Esc - меню, M - звук\n\n"
                    "Нажмите Enter, чтобы вернуться");
                break;

            case GameState::Ending:
                drawInfoScreen("Конец",
                    "Спасибо за игру!\n\n"
                    "Нажмите Enter, чтобы вернуться в меню");
                break;

            default:
                break;
        }
    }

    window.display();
}
