#pragma once

#include <SFML/Graphics.hpp>

#include <string>

#include "2d.h"
#include "DialogPanel.h"
#include "GameState.h"
#include "menu.h"

class Game
{
private:
    sf::RenderWindow window;

    sf::Font uiFont;    // меню и карта
    sf::Font storyFont; // диалоги

    Menu menu;
    Menu settings;
    DialogueManager dialogue;
    TPUGameModule map;

    GameState currentState = GameState::MainMenu;
    GameState resumeState = GameState::Dialogue;
    bool gameInProgress = false;
    std::string pendingDialog; // диалог, который ждёт, пока игрок дойдёт до места
    int textSpeedIndex = 1;

    void processEvents();
    void handleEvent(const sf::Event& event);
    void update(float dt);
    void render();

    void handleMenu(const sf::Event& event, Menu& activeMenu);
    void activateMainMenu(int index);
    void activateSettings(int index);
    void refreshMainMenu();
    void refreshSettings();

    void newGame();
    void openMenu();
    void goToDialog(const std::string& id);
    void applyTransition();
    void checkMapTarget();

    void drawInfoScreen(const std::string& title, const std::string& body);

public:
    Game();

    void run();
};
