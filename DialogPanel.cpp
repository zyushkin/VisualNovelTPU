#include "DialogPanel.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

#include <nlohmann/json.hpp>

#include "ui.h"

using json = nlohmann::json;

namespace
{
// Размер «холста» диалогов. Под него расставлены портреты в dialogue.json
const sf::Vector2f CANVAS(1920.f, 1080.f);

const sf::Vector2f PANEL_POS(96.f, 741.f);
const sf::Vector2f PANEL_SIZE(1728.f, 324.f);
constexpr float PANEL_PADDING = 32.f;
constexpr unsigned int TEXT_SIZE = 34;
constexpr float TEXT_TOP = 76.f;
constexpr float LINE_SPACING = 1.15f;

const sf::Vector2f HISTORY_POS(288.f, 108.f);
const sf::Vector2f HISTORY_SIZE(1344.f, 864.f);
constexpr unsigned int HISTORY_TEXT_SIZE = 28;

const sf::Color NORMAL_COLOR(60, 60, 120, 220);
const sf::Color HOVER_COLOR(100, 100, 180, 240);
}

// ---------------------------------------------------------------- Button

Button::Button(const sf::Font& font, const sf::String& text,
    sf::Vector2f position, sf::Vector2f size, unsigned int characterSize)
    : m_rect(size), m_text(font, text, characterSize)
{
    m_rect.setPosition(position);
    m_rect.setFillColor(NORMAL_COLOR);
    m_rect.setOutlineThickness(2);
    m_rect.setOutlineColor(sf::Color(150, 150, 200));
    m_text.setFillColor(sf::Color::White);
    centerText();
}

void Button::centerText()
{
    centerAt(m_text, m_rect.getPosition() + m_rect.getSize() / 2.f);
}

void Button::setPosition(sf::Vector2f pos) {
    m_rect.setPosition(pos);
    centerText();
}

void Button::setSize(sf::Vector2f size) {
    m_rect.setSize(size);
    centerText();
}

bool Button::contains(sf::Vector2f point) const {
    return m_rect.getGlobalBounds().contains(point);
}

void Button::updateHover(sf::Vector2f mouse) {
    m_rect.setFillColor(contains(mouse) ? HOVER_COLOR : NORMAL_COLOR);
}

bool Button::click(sf::Vector2f point) {
    if (!contains(point))
        return false;

    if (m_callback) {
        // Копия нужна: обработчик может удалить эту самую кнопку
        const auto callback = m_callback;
        callback();
    }
    return true;
}

void Button::setCallback(std::function<void()> callback) {
    m_callback = std::move(callback);
}

void Button::draw(sf::RenderWindow& window) const {
    window.draw(m_rect);
    window.draw(m_text);
}

// ---------------------------------------------------------------- DialogueManager

DialogueManager::DialogueManager(const sf::Font& font,
    sf::Vector2f defaultPortraitPos, float defaultPortraitScale)
    : m_font(font),
    m_defaultPortraitPos(defaultPortraitPos),
    m_defaultPortraitScale(defaultPortraitScale)
{
    if (m_letterSoundBuffer.loadFromFile("click.wav")) {
        m_letterSound.emplace(m_letterSoundBuffer);
    }
    else {
        std::cerr << "Предупреждение: не удалось загрузить звук 'click.wav'\n";
    }

    setupUI();
}

void DialogueManager::setupUI() {
    const sf::Vector2f size(170.f, 52.f);
    float x = CANVAS.x - 15.f - size.x;

    auto addButton = [&](const std::string& title, std::function<void()> callback) {
        auto button = std::make_unique<Button>(m_font, fromUtf8(title), sf::Vector2f(x, 15.f), size);
        button->setCallback(std::move(callback));
        m_buttons.push_back(std::move(button));
        x -= size.x + 10.f;
    };

    addButton("Скрыть", [this]() { toggleDialogue(); });
    addButton("История", [this]() { m_showHistory = true; m_historyScroll = 0; });
    addButton("Пропуск", [this]() { skipDialogue(); });

    m_showBtn = std::make_unique<Button>(m_font, fromUtf8("Показать"),
        sf::Vector2f(CANVAS.x - 15.f - size.x, 15.f), size);
    m_showBtn->setCallback([this]() { toggleDialogue(); });

    m_historyCloseBtn = std::make_unique<Button>(m_font, fromUtf8("Закрыть"),
        sf::Vector2f(HISTORY_POS.x + HISTORY_SIZE.x - size.x - 20.f, HISTORY_POS.y + 20.f), size);
    m_historyCloseBtn->setCallback([this]() { m_showHistory = false; });
}

bool DialogueManager::loadFromFile(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Не удалось открыть файл " << filename << std::endl;
        return false;
    }
    json data;
    try {
        file >> data;
    }
    catch (const std::exception& e) {
        std::cerr << "Ошибка парсинга JSON: " << e.what() << std::endl;
        return false;
    }

    auto parseNodes = [&](const json& nodesData) {
        std::unordered_map<int, DialogueNode> nodes;
        for (const auto& item : nodesData.items()) {
            try {
                const json& nodeData = item.value();
                DialogueNode node;
                node.id = std::stoi(item.key());
                node.speaker = nodeData.value("speaker", "");
                node.text = nodeData.value("text", "");
                node.backgroundFile = nodeData.value("background", "");
                node.nextNodeId = nodeData.value("next", -1);
                node.nextDialogId = nodeData.value("nextDialog", "");

                auto parsePortrait = [&](const json& p, const char* fileKey,
                    const char* xKey, const char* yKey, const char* scaleKey) {
                    PortraitData pd;
                    pd.file = p.value(fileKey, "");
                    pd.x = p.value(xKey, m_defaultPortraitPos.x);
                    pd.y = p.value(yKey, m_defaultPortraitPos.y);
                    pd.scale = p.value(scaleKey, m_defaultPortraitScale);
                    if (!pd.file.empty())
                        node.portraits.push_back(pd);
                };

                if (nodeData.contains("portraits") && nodeData["portraits"].is_array()) {
                    for (const auto& p : nodeData["portraits"])
                        parsePortrait(p, "file", "x", "y", "scale");
                }
                else {
                    parsePortrait(nodeData, "portrait", "portraitX", "portraitY", "portraitScale");
                }

                for (const auto& opt : nodeData.value("options", json::array())) {
                    DialogueOption option;
                    option.text = opt.value("text", "");
                    option.nextNodeId = opt.value("next", -1);
                    option.nextDialogId = opt.value("nextDialog", "");
                    node.options.push_back(option);
                }
                nodes[node.id] = std::move(node);
            }
            catch (const std::exception& e) {
                std::cerr << "Ошибка в узле " << item.key() << ": " << e.what() << std::endl;
            }
        }
        return nodes;
    };

    auto parseDialogue = [&](const std::string& id, const json& dialogData) {
        if (!dialogData.contains("nodes")) {
            std::cerr << "В диалоге " << id << " отсутствует поле 'nodes'" << std::endl;
            return;
        }
        Dialogue dialogue;
        dialogue.nodes = parseNodes(dialogData["nodes"]);

        if (dialogData.contains("location")) {
            try {
                const json& place = dialogData["location"];
                MapLocation location;
                location.building = place.value("building", "");
                location.floor = place.value("floor", 0);
                location.objective = place.value("objective", "");
                if (place.contains("x") && place.contains("y"))
                    location.tile = sf::Vector2i(place["x"].get<int>(), place["y"].get<int>());
                dialogue.location = location;
            }
            catch (const std::exception& e) {
                std::cerr << "Ошибка в location диалога " << id << ": " << e.what() << std::endl;
            }
        }
        m_dialogs[id] = std::move(dialogue);
    };

    m_dialogs.clear();
    m_nodes = nullptr;
    m_node = nullptr;

    if (data.contains("dialogs")) {
        for (const auto& item : data["dialogs"].items())
            parseDialogue(item.key(), item.value());
    }
    else {
        parseDialogue("default", data);
    }

    if (m_dialogs.empty()) {
        std::cerr << "Не найдено ни одного диалога." << std::endl;
        return false;
    }

    m_startDialogId = data.value("start", "default");
    if (!hasDialog(m_startDialogId)) {
        std::cerr << "Стартовый диалог '" << m_startDialogId << "' не найден." << std::endl;
        return false;
    }

    checkData();
    return true;
}

// Пишет в консоль про битые ссылки и отсутствующие файлы, чтобы их было легко найти
void DialogueManager::checkData() const {
    std::set<std::string> missingFiles;

    for (const auto& entry : m_dialogs) {
        const std::string& dialogId = entry.first;
        const Dialogue& dialogue = entry.second;
        if (dialogue.nodes.count(0) == 0)
            std::cerr << "В диалоге " << dialogId << " нет узла 0" << std::endl;

        auto checkLink = [&](const std::string& nextDialog, int nextNode) {
            if (!nextDialog.empty()) {
                if (!hasDialog(nextDialog))
                    std::cerr << dialogId << ": нет диалога " << nextDialog << std::endl;
            }
            else if (nextNode != -1 && dialogue.nodes.count(nextNode) == 0) {
                std::cerr << dialogId << ": нет узла " << nextNode << std::endl;
            }
        };

        auto checkFile = [&](const std::string& name) {
            if (!name.empty() && !std::filesystem::exists(std::filesystem::u8path(name)))
                missingFiles.insert(name);
        };

        for (const auto& [nodeId, node] : dialogue.nodes) {
            checkLink(node.nextDialogId, node.nextNodeId);
            for (const auto& option : node.options)
                checkLink(option.nextDialogId, option.nextNodeId);

            checkFile(node.backgroundFile);
            for (const auto& portrait : node.portraits)
                checkFile(portrait.file);
        }
    }

    for (const auto& name : missingFiles)
        std::cerr << "Предупреждение: нет файла картинки " << name << std::endl;
}

bool DialogueManager::hasDialog(const std::string& id) const {
    return m_dialogs.count(id) != 0;
}

const MapLocation* DialogueManager::location(const std::string& id) const {
    const auto it = m_dialogs.find(id);
    if (it == m_dialogs.end() || !it->second.location)
        return nullptr;
    return &*it->second.location;
}

const std::string& DialogueManager::startDialogId() const {
    return m_startDialogId;
}

const std::unordered_map<std::string, Dialogue>& DialogueManager::dialogs() const {
    return m_dialogs;
}

bool DialogueManager::loadDialogById(const std::string& id) {
    const auto it = m_dialogs.find(id);
    if (it == m_dialogs.end()) {
        std::cerr << "Диалог с ID '" << id << "' не найден!" << std::endl;
        return false;
    }
    m_nodes = &it->second.nodes;
    m_node = nullptr;
    m_transition.reset();
    m_optionButtons.clear();
    m_dialogueVisible = true;
    m_showHistory = false;
    goToNode(0);
    return true;
}

void DialogueManager::reset() {
    m_history.clear();
    m_transition.reset();
    m_nodes = nullptr;
    m_node = nullptr;
    m_background = nullptr;
    m_optionButtons.clear();
    m_dialogueVisible = true;
    m_showHistory = false;
}

std::optional<DialogueManager::Transition> DialogueManager::takeTransition() {
    std::optional<Transition> result = std::move(m_transition);
    m_transition.reset();
    return result;
}

void DialogueManager::goToNode(int id) {
    const auto it = m_nodes->find(id);
    if (it == m_nodes->end()) {
        std::cerr << "Ошибка: узел " << id << " не существует!" << std::endl;
        m_transition = Transition{};
        return;
    }
    m_node = &it->second;

    const float textWidth = PANEL_SIZE.x - 2.f * PANEL_PADDING;
    m_fullString = wrapText(fromUtf8(m_node->text), m_font, TEXT_SIZE, textWidth);
    m_charIndex = 0;
    m_accumulatedTime = 0.f;
    m_panelOpacity = 0.f;

    if (m_node->speaker.empty())
        m_history.push_back(m_node->text);
    else
        m_history.push_back(m_node->speaker + ": " + m_node->text);

    if (!m_node->backgroundFile.empty())
        m_background = texture(m_node->backgroundFile);

    // Кнопки вариантов ставим под уже перенесённым текстом, чтобы они его не перекрывали
    m_optionButtons.clear();
    const std::size_t count = m_node->options.size();
    if (count == 0)
        return;

    sf::Text measure(m_font, m_fullString, TEXT_SIZE);
    measure.setLineSpacing(LINE_SPACING);
    const sf::FloatRect bounds = measure.getLocalBounds();

    const float height = 52.f;
    const float gap = 10.f;
    const float needed = count * height + (count - 1) * gap;
    const float textBottom = PANEL_POS.y + TEXT_TOP + bounds.position.y + bounds.size.y;
    float y = std::min(textBottom + 20.f, PANEL_POS.y + PANEL_SIZE.y - needed - 12.f);

    for (std::size_t i = 0; i < count; ++i) {
        const DialogueOption option = m_node->options[i];
        auto button = std::make_unique<Button>(m_font,
            fromUtf8(std::to_string(i + 1) + ". " + option.text),
            sf::Vector2f(PANEL_POS.x + PANEL_PADDING, y),
            sf::Vector2f(PANEL_SIZE.x * 0.7f, height), 30);
        button->setCallback([this, option]() { chooseOption(option); });
        m_optionButtons.push_back(std::move(button));
        y += height + gap;
    }
}

const sf::Texture* DialogueManager::texture(const std::string& file) {
    const auto found = m_textures.find(file);
    if (found != m_textures.end())
        return found->second.get();

    auto loaded = std::make_unique<sf::Texture>();
    if (loaded->loadFromFile(std::filesystem::u8path(file))) {
        loaded->setSmooth(true);
    }
    else {
        std::cerr << "Не удалось загрузить картинку: " << file << std::endl;
        loaded.reset();
    }
    return (m_textures[file] = std::move(loaded)).get();
}

void DialogueManager::revealText() {
    m_charIndex = m_fullString.getSize();
}

void DialogueManager::advance() {
    if (!m_node)
        return;

    if (m_charIndex < m_fullString.getSize()) {
        revealText();
    }
    else if (!m_node->options.empty()) {
        // ждём, пока игрок выберет вариант
    }
    else if (!m_node->nextDialogId.empty()) {
        m_transition = Transition{m_node->nextDialogId};
    }
    else if (m_node->nextNodeId != -1) {
        goToNode(m_node->nextNodeId);
    }
    else {
        m_transition = Transition{};
    }
}

void DialogueManager::chooseOption(const DialogueOption& option) {
    if (!option.nextDialogId.empty()) {
        m_transition = Transition{option.nextDialogId};
    }
    else if (option.nextNodeId == -1) {
        m_transition = Transition{};
    }
    else {
        goToNode(option.nextNodeId);
    }
}

// Пропуск перематывает до следующей реплики, но на выборе останавливается
void DialogueManager::skipDialogue() {
    revealText();
    advance();
}

void DialogueManager::toggleDialogue() {
    m_dialogueVisible = !m_dialogueVisible;
    if (m_dialogueVisible)
        m_panelOpacity = 0.f;
}

bool DialogueManager::closeHistory() {
    const bool wasOpen = m_showHistory;
    m_showHistory = false;
    return wasOpen;
}

void DialogueManager::setSoundEnabled(bool enabled) {
    m_soundEnabled = enabled;
}

bool DialogueManager::isSoundEnabled() const {
    return m_soundEnabled;
}

void DialogueManager::setTextSpeed(float secondsPerChar) {
    m_textSpeed = secondsPerChar;
}

void DialogueManager::update(float deltaTime) {
    if (!m_node || !m_dialogueVisible || m_showHistory)
        return;

    m_panelOpacity = std::min(220.f, m_panelOpacity + 600.f * deltaTime);

    if (m_charIndex >= m_fullString.getSize())
        return;

    if (m_textSpeed <= 0.f) {
        revealText();
        return;
    }

    m_accumulatedTime += deltaTime;
    bool typed = false;
    while (m_accumulatedTime >= m_textSpeed && m_charIndex < m_fullString.getSize()) {
        m_accumulatedTime -= m_textSpeed;
        ++m_charIndex;
        typed = true;
    }

    if (typed && m_soundEnabled && m_letterSound)
        m_letterSound->play();
}

void DialogueManager::scrollHistory(int step) {
    if (step > 0 && m_historyScroll + 1 < m_history.size())
        ++m_historyScroll;
    else if (step < 0 && m_historyScroll > 0)
        --m_historyScroll;
}

void DialogueManager::handleEvent(const sf::Event& event, const sf::RenderWindow& window) {
    if (!m_node)
        return;

    const sf::View view = letterboxView(CANVAS, window.getSize());

    if (const auto* moved = event.getIf<sf::Event::MouseMoved>()) {
        const sf::Vector2f mouse = window.mapPixelToCoords(moved->position, view);
        for (auto& btn : m_buttons) btn->updateHover(mouse);
        for (auto& btn : m_optionButtons) btn->updateHover(mouse);
        m_showBtn->updateHover(mouse);
        m_historyCloseBtn->updateHover(mouse);
        return;
    }

    if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) {
        if (m_showHistory)
            scrollHistory(wheel->delta > 0 ? 1 : -1);
        return;
    }

    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        using Scan = sf::Keyboard::Scan;
        const bool confirm = key->scancode == Scan::Space || key->scancode == Scan::Enter
            || key->scancode == Scan::NumpadEnter;

        if (m_showHistory) {
            if (key->scancode == Scan::Up) scrollHistory(1);
            if (key->scancode == Scan::Down) scrollHistory(-1);
        }
        else if (!m_dialogueVisible) {
            if (confirm) toggleDialogue();
        }
        else if (confirm) {
            advance();
        }
        else {
            // Клавиши 1, 2, ... выбирают вариант ответа
            const int index = static_cast<int>(key->scancode) - static_cast<int>(Scan::Num1);
            if (index >= 0 && index < 9 && index < static_cast<int>(m_node->options.size())) {
                const DialogueOption option = m_node->options[index];
                chooseOption(option);
            }
        }
        return;
    }

    const auto* pressed = event.getIf<sf::Event::MouseButtonPressed>();
    if (!pressed || pressed->button != sf::Mouse::Button::Left)
        return;

    const sf::Vector2f mouse = window.mapPixelToCoords(pressed->position, view);

    if (m_showHistory) {
        m_historyCloseBtn->click(mouse);
        return;
    }
    if (!m_dialogueVisible) {
        m_showBtn->click(mouse);
        return;
    }
    for (auto& btn : m_buttons) {
        if (btn->click(mouse)) return;
    }
    for (auto& btn : m_optionButtons) {
        if (btn->click(mouse)) return;
    }
    advance();
}

void DialogueManager::drawBackground(sf::RenderWindow& window) {
    if (m_background) {
        // Заполняем весь экран без искажения пропорций (края могут обрезаться)
        const sf::Vector2f size(m_background->getSize());
        const float scale = std::max(CANVAS.x / size.x, CANVAS.y / size.y);
        sf::Sprite sprite(*m_background);
        sprite.setScale({scale, scale});
        sprite.setPosition((CANVAS - size * scale) / 2.f);
        window.draw(sprite);
    }
    else {
        // Картинки фона нет: рисуем градиент вместо чёрного экрана
        const sf::Color top(70, 90, 140);
        const sf::Color bottom(30, 30, 55);
        const sf::Vertex quad[] = {
            {{0.f, 0.f}, top}, {{CANVAS.x, 0.f}, top},
            {{0.f, CANVAS.y}, bottom}, {{CANVAS.x, CANVAS.y}, bottom}
        };
        window.draw(quad, 4, sf::PrimitiveType::TriangleStrip);
    }
}

void DialogueManager::draw(sf::RenderWindow& window) {
    if (!m_node)
        return;

    window.setView(letterboxView(CANVAS, window.getSize()));
    drawBackground(window);

    for (const auto& pd : m_node->portraits) {
        if (const sf::Texture* tex = texture(pd.file)) {
            sf::Sprite sprite(*tex);
            sprite.setPosition({pd.x, pd.y});
            sprite.setScale({pd.scale, pd.scale});
            window.draw(sprite);
        }
    }

    if (m_showHistory) {
        drawHistory(window);
    }
    else if (!m_dialogueVisible) {
        m_showBtn->draw(window);
    }
    else {
        drawPanel(window);
        for (auto& btn : m_optionButtons) btn->draw(window);
        for (auto& btn : m_buttons) btn->draw(window);
    }
}

void DialogueManager::drawPanel(sf::RenderWindow& window) {
    sf::RectangleShape panel(PANEL_SIZE);
    panel.setPosition(PANEL_POS);
    panel.setFillColor(sf::Color(0, 0, 0, static_cast<std::uint8_t>(m_panelOpacity)));
    panel.setOutlineThickness(2);
    panel.setOutlineColor(sf::Color(80, 80, 150));
    window.draw(panel);

    if (!m_node->speaker.empty()) {
        sf::Text nameText(m_font, fromUtf8(m_node->speaker), 30);
        nameText.setFillColor(sf::Color(150, 200, 255));
        const float width = std::max(300.f, nameText.getLocalBounds().size.x + 40.f);

        sf::RectangleShape nameBox({width, 46.f});
        nameBox.setPosition(PANEL_POS + sf::Vector2f(PANEL_PADDING, 14.f));
        nameBox.setFillColor(sf::Color(40, 40, 80, 200));
        nameBox.setOutlineThickness(1);
        nameBox.setOutlineColor(sf::Color(100, 100, 200));
        window.draw(nameBox);

        nameText.setPosition(nameBox.getPosition() + sf::Vector2f(16.f, 4.f));
        window.draw(nameText);
    }

    sf::Text text(m_font, m_fullString.substring(0, m_charIndex), TEXT_SIZE);
    text.setPosition(PANEL_POS + sf::Vector2f(PANEL_PADDING, TEXT_TOP));
    text.setFillColor(sf::Color::White);
    text.setLineSpacing(LINE_SPACING);
    window.draw(text);

    if (m_charIndex >= m_fullString.getSize()) {
        sf::Text hint(m_font, fromUtf8(m_node->options.empty()
            ? "Нажмите для продолжения" : "Выберите вариант"), 22);
        hint.setFillColor(sf::Color(200, 200, 200, 160));
        hint.setPosition({PANEL_POS.x + PANEL_SIZE.x - hint.getLocalBounds().size.x - PANEL_PADDING,
            PANEL_POS.y + PANEL_SIZE.y - 40.f});
        window.draw(hint);
    }
}

void DialogueManager::drawHistory(sf::RenderWindow& window) {
    sf::RectangleShape overlay(CANVAS);
    overlay.setFillColor(sf::Color(0, 0, 0, 200));
    window.draw(overlay);

    sf::RectangleShape panel(HISTORY_SIZE);
    panel.setPosition(HISTORY_POS);
    panel.setFillColor(sf::Color(20, 20, 40, 230));
    panel.setOutlineThickness(2);
    panel.setOutlineColor(sf::Color(150, 150, 200));
    window.draw(panel);

    sf::Text title(m_font, fromUtf8("История диалога"), 36);
    title.setPosition(HISTORY_POS + sf::Vector2f(30.f, 20.f));
    window.draw(title);

    m_historyCloseBtn->draw(window);

    // Новые реплики внизу; идём от них вверх, пока хватает места
    const float top = HISTORY_POS.y + 90.f;
    float y = HISTORY_POS.y + HISTORY_SIZE.y - 20.f;

    for (std::size_t i = m_history.size() - std::min(m_historyScroll, m_history.size()); i-- > 0;) {
        sf::Text line(m_font, wrapText(fromUtf8(m_history[i]), m_font, HISTORY_TEXT_SIZE,
            HISTORY_SIZE.x - 60.f), HISTORY_TEXT_SIZE);
        const sf::FloatRect bounds = line.getLocalBounds();
        y -= bounds.position.y + bounds.size.y + 18.f;
        if (y < top)
            break;

        line.setPosition({HISTORY_POS.x + 30.f, y});
        line.setFillColor(sf::Color(200, 200, 220));
        window.draw(line);
    }
}
