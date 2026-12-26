#pragma once

#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "MapLocation.h"

struct DialogueOption {
    std::string text;
    int nextNodeId = -1;
    std::string nextDialogId;
};

struct PortraitData {
    std::string file;
    float x = 0.f;
    float y = 0.f;
    float scale = 1.f;
};

struct DialogueNode {
    int id = 0;
    std::string speaker;
    std::string text;
    std::vector<PortraitData> portraits;
    std::string backgroundFile;
    int nextNodeId = -1;
    std::string nextDialogId;
    std::vector<DialogueOption> options;
};

struct Dialogue {
    std::optional<MapLocation> location;
    std::unordered_map<int, DialogueNode> nodes;
};

class Button {
public:
    Button(const sf::Font& font, const sf::String& text,
        sf::Vector2f position, sf::Vector2f size, unsigned int characterSize = 28);

    void setPosition(sf::Vector2f pos);
    void setSize(sf::Vector2f size);
    bool contains(sf::Vector2f point) const;
    void updateHover(sf::Vector2f mouse);
    bool click(sf::Vector2f point);
    void setCallback(std::function<void()> callback);
    void draw(sf::RenderWindow& window) const;

private:
    void centerText();

    sf::RectangleShape m_rect;
    sf::Text m_text;
    std::function<void()> m_callback;
};

class DialogueManager {
public:
    // Диалог закончился: надо перейти к nextDialogId,
    // а если строка пустая, то история окончена
    struct Transition {
        std::string nextDialogId;
    };

    explicit DialogueManager(const sf::Font& font,
        sf::Vector2f defaultPortraitPos = {400.f, 250.f},
        float defaultPortraitScale = 0.8f);

    bool loadFromFile(const std::string& filename);
    bool loadDialogById(const std::string& id);
    bool hasDialog(const std::string& id) const;
    const MapLocation* location(const std::string& id) const;
    const std::string& startDialogId() const;
    const std::unordered_map<std::string, Dialogue>& dialogs() const;

    std::optional<Transition> takeTransition();
    void reset();

    void update(float deltaTime);
    void handleEvent(const sf::Event& event, const sf::RenderWindow& window);
    void draw(sf::RenderWindow& window);

    // true, если окно истории было открыто и мы его закрыли
    bool closeHistory();

    void setSoundEnabled(bool enabled);
    bool isSoundEnabled() const;
    void setTextSpeed(float secondsPerChar);

private:
    void setupUI();
    void checkData() const;
    void goToNode(int id);
    void advance();
    void chooseOption(const DialogueOption& option);
    void revealText();
    void toggleDialogue();
    void skipDialogue();
    void drawBackground(sf::RenderWindow& window);
    void drawPanel(sf::RenderWindow& window);
    void drawHistory(sf::RenderWindow& window);
    void scrollHistory(int step);
    const sf::Texture* texture(const std::string& file);

    const sf::Font& m_font;

    std::unordered_map<std::string, Dialogue> m_dialogs;
    std::string m_startDialogId;
    const std::unordered_map<int, DialogueNode>* m_nodes = nullptr;
    const DialogueNode* m_node = nullptr;
    std::optional<Transition> m_transition;

    sf::String m_fullString;
    std::size_t m_charIndex = 0;
    float m_textSpeed = 0.04f;
    float m_accumulatedTime = 0.f;
    float m_panelOpacity = 0.f;

    bool m_dialogueVisible = true;
    bool m_showHistory = false;
    std::size_t m_historyScroll = 0;
    std::vector<std::string> m_history;

    sf::SoundBuffer m_letterSoundBuffer;
    std::optional<sf::Sound> m_letterSound;
    bool m_soundEnabled = true;

    std::unordered_map<std::string, std::unique_ptr<sf::Texture>> m_textures;
    const sf::Texture* m_background = nullptr;

    sf::Vector2f m_defaultPortraitPos;
    float m_defaultPortraitScale;

    std::vector<std::unique_ptr<Button>> m_optionButtons;
    std::vector<std::unique_ptr<Button>> m_buttons;
    std::unique_ptr<Button> m_showBtn;
    std::unique_ptr<Button> m_historyCloseBtn;
};
