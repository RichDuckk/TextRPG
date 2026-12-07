#include <SFML/Graphics.hpp>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "game_types.hpp"
#include "scene_data.hpp"

namespace {

constexpr unsigned int windowWidth = 1440;
// На macOS часть высоты окна занимает заголовок системы, поэтому оставляю запас снизу.
constexpr unsigned int windowHeight = 780;
const sf::Color backgroundColor(12, 24, 39);
const sf::Color panelColor(24, 42, 60);
const sf::Color panelEdge(61, 93, 113);
const sf::Color iceColor(133, 202, 229);
const sf::Color textColor(232, 236, 237);
const sf::Color mutedColor(155, 175, 188);
const sf::Color goldColor(222, 188, 107);

struct Button {
    sf::FloatRect bounds;
    std::string label;
    std::string action;
    bool enabled = true;
};

std::string readSceneText(const std::string& id) {
    std::ifstream file("data/scenes/" + id + ".txt");
    if (!file) return "Не удалось открыть текст сцены: data/scenes/" + id + ".txt";
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

const Scene* findScene(const std::string& id) {
    for (const Scene& scene : scenes) {
        if (scene.id == id) return &scene;
    }
    return nullptr;
}

int getStat(const Player& player, const std::string& name) {
    if (name == "Сила") return player.strength;
    if (name == "Стужа") return player.frostMagic;
    if (name == "Ловкость") return player.dexterity;
    return 0;
}

int getItemCount(const Player& player, const std::string& name) {
    const auto item = player.inventory.find(name);
    return item == player.inventory.end() ? 0 : item->second;
}

bool meetsRequirements(const Player& player, const std::vector<Requirement>& requirements) {
    for (const Requirement& requirement : requirements) {
        const int value = requirement.type == RequirementType::stat
                              ? getStat(player, requirement.name)
                              : getItemCount(player, requirement.name);
        if (value < requirement.amount) return false;
    }
    return true;
}

std::string describeRequirements(const std::vector<Requirement>& requirements) {
    std::string result;
    for (const Requirement& requirement : requirements) {
        if (!result.empty()) result += ", ";
        result += requirement.name;
        result += requirement.type == RequirementType::stat ? " ≥ " : " × ";
        result += std::to_string(requirement.amount);
    }
    return result;
}

std::size_t displayCharacters(const std::string& text) {
    std::size_t count = 0;
    for (unsigned char byte : text) {
        if ((byte & 0xC0) != 0x80) ++count;
    }
    return count;
}

std::vector<std::string> wrapWords(const std::string& text, std::size_t maxCharacters) {
    std::vector<std::string> result;
    std::istringstream words(text);
    std::string word;
    std::string line;
    while (words >> word) {
        if (!line.empty() && displayCharacters(line) + displayCharacters(word) + 1 > maxCharacters) {
            result.push_back(line);
            line.clear();
        }
        if (!line.empty()) line += ' ';
        line += word;
    }
    if (!line.empty()) result.push_back(line);
    if (result.empty()) result.emplace_back();
    return result;
}

std::vector<std::string> wrapParagraphs(const std::string& text, std::size_t maxCharacters) {
    std::vector<std::string> lines;
    std::istringstream source(text);
    std::string sourceLine;
    std::string narrativeBlock;
    bool previousWasDialogue = false;
    auto flushNarrative = [&]() {
        if (narrativeBlock.empty()) return;
        if (!lines.empty() && !lines.back().empty()) lines.emplace_back();
        auto wrapped = wrapWords(narrativeBlock, maxCharacters);
        lines.insert(lines.end(), wrapped.begin(), wrapped.end());
        lines.emplace_back();
        narrativeBlock.clear();
        previousWasDialogue = false;
    };

    while (std::getline(source, sourceLine)) {
        if (!sourceLine.empty() && sourceLine.back() == '\r') sourceLine.pop_back();
        const std::size_t first = sourceLine.find_first_not_of(" \t");
        if (first == std::string::npos) {
            flushNarrative();
            continue;
        }
        sourceLine.erase(0, first);
        const bool isDialogue = sourceLine.find(':') != std::string::npos
                                && sourceLine.find(':') < 32;
        if (isDialogue) {
            flushNarrative();
            if (previousWasDialogue == false && !lines.empty() && !lines.back().empty()) {
                lines.emplace_back();
            }
            auto wrapped = wrapWords(sourceLine, maxCharacters);
            lines.insert(lines.end(), wrapped.begin(), wrapped.end());
            previousWasDialogue = true;
        } else {
            if (!narrativeBlock.empty()) narrativeBlock += ' ';
            narrativeBlock += sourceLine;
        }
    }
    flushNarrative();
    while (!lines.empty() && lines.back().empty()) lines.pop_back();
    return lines;
}

bool loadFont(sf::Font& font) {
    const std::vector<std::string> fontPaths{
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/Library/Fonts/Arial.ttf",
        "/System/Library/Fonts/SFNS.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "C:/Windows/Fonts/arial.ttf"
    };
    for (const std::string& path : fontPaths) {
        if (font.openFromFile(path)) return true;
    }
    return false;
}

void drawText(sf::RenderWindow& window, const sf::Font& font, const std::string& value,
              float x, float y, unsigned int size, sf::Color color = textColor) {
    const sf::String unicodeValue = sf::String::fromUtf8(value.begin(), value.end());
    sf::Text text(font, unicodeValue, size);
    text.setFillColor(color);
    text.setPosition({x, y});
    window.draw(text);
}

void drawPanel(sf::RenderWindow& window, float x, float y, float width, float height,
               sf::Color fill = panelColor) {
    sf::RectangleShape panel({width, height});
    panel.setPosition({x, y});
    panel.setFillColor(fill);
    panel.setOutlineColor(panelEdge);
    panel.setOutlineThickness(1.0F);
    window.draw(panel);
}

void drawButton(sf::RenderWindow& window, const sf::Font& font, std::vector<Button>& buttons,
                const std::string& label, const std::string& action,
                float x, float y, float width, float height, bool enabled = true) {
    Button button{{{x, y}, {width, height}}, label, action, enabled};
    buttons.push_back(button);

    sf::RectangleShape shape({width, height});
    shape.setPosition({x, y});
    shape.setFillColor(enabled ? sf::Color(36, 67, 87) : sf::Color(35, 44, 53));
    shape.setOutlineColor(enabled ? iceColor : sf::Color(74, 86, 96));
    shape.setOutlineThickness(1.5F);
    window.draw(shape);

    const sf::Color labelColor = enabled ? textColor : mutedColor;
    const std::size_t maxCharacters = std::max<std::size_t>(18, static_cast<std::size_t>(width / 10.0F));
    const auto lines = wrapWords(label, maxCharacters);
    const float lineHeight = 19.0F;
    const float startY = y + (height - lineHeight * static_cast<float>(lines.size())) / 2.0F;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        drawText(window, font, lines[i], x + 16.0F,
                 startY + static_cast<float>(i) * lineHeight, 18, labelColor);
    }
}

void drawTitle(sf::RenderWindow& window, const sf::Font& font, const std::string& subtitle = {}) {
    drawText(window, font, "ЛЕДЯНОЙ ТРОН", 52, 28, 30, iceColor);
    if (!subtitle.empty()) drawText(window, font, subtitle, 54, 68, 16, mutedColor);
}

sf::View makeWindowView(sf::Vector2u pixelSize) {
    sf::View view(sf::FloatRect({0.0F, 0.0F},
                                {static_cast<float>(windowWidth), static_cast<float>(windowHeight)}));
    if (pixelSize.x == 0 || pixelSize.y == 0) return view;

    const float windowRatio = static_cast<float>(pixelSize.x) / static_cast<float>(pixelSize.y);
    const float designRatio = static_cast<float>(windowWidth) / static_cast<float>(windowHeight);
    float width = 1.0F;
    float height = 1.0F;
    float left = 0.0F;
    float top = 0.0F;

    if (windowRatio > designRatio) {
        width = designRatio / windowRatio;
        left = (1.0F - width) / 2.0F;
    } else {
        height = windowRatio / designRatio;
        top = (1.0F - height) / 2.0F;
    }
    view.setViewport(sf::FloatRect({left, top}, {width, height}));
    return view;
}

void enterScene(const std::string& id, Player& player, const Scene*& currentScene,
                std::string& narrative, std::size_t& scrollOffset) {
    currentScene = findScene(id);
    if (currentScene == nullptr) {
        narrative = "Не удалось найти следующую сцену.";
        return;
    }
    for (const Reward& reward : currentScene->rewards) {
        player.inventory[reward.item] += reward.amount;
    }
    for (const StatReward& reward : currentScene->statRewards) {
        if (reward.stat == "Сила") player.strength += reward.amount;
        else if (reward.stat == "Стужа") player.frostMagic += reward.amount;
        else if (reward.stat == "Ловкость") player.dexterity += reward.amount;
    }
    narrative = readSceneText(id);
    scrollOffset = 0;
}

void drawMenu(sf::RenderWindow& window, const sf::Font& font, std::vector<Button>& buttons) {
    drawTitle(window, font, "Текстовая RPG о зимнем лесу и людях северной деревни");
    drawPanel(window, 280, 170, 880, 560);
    drawText(window, font, "Северный лес", 360, 240, 42, textColor);
    drawText(window, font, "Снег заглушает шаги. Где-то впереди ждёт первая добыча.",
             362, 305, 22, mutedColor);
    drawButton(window, font, buttons, "Начать игру", "new_game", 360, 430, 340, 66);
    drawButton(window, font, buttons, "Выйти", "quit", 360, 515, 340, 66);
    drawText(window, font, "Первый оконный прототип", 362, 670, 16, mutedColor);
}

void drawCharacterSetup(sf::RenderWindow& window, const sf::Font& font,
                        std::vector<Button>& buttons, const Player& player) {
    drawTitle(window, font, "Распредели три свободных очка между характеристиками");
    drawPanel(window, 270, 150, 900, 600);
    drawText(window, font, "Подготовка к охоте", 330, 205, 34, textColor);
    drawText(window, font, "Свободных очков: " + std::to_string(player.freePoints),
             332, 265, 22, goldColor);

    const std::vector<std::pair<std::string, int>> stats{
        {"Сила", player.strength}, {"Стужа", player.frostMagic},
        {"Ловкость", player.dexterity}
    };
    const std::vector<std::string> actions{"strength", "frost", "dexterity"};
    for (std::size_t i = 0; i < stats.size(); ++i) {
        const float y = 335.0F + static_cast<float>(i) * 92.0F;
        drawText(window, font, stats[i].first + ": " + std::to_string(stats[i].second),
                 350, y + 10, 25, textColor);
        drawButton(window, font, buttons, "+1", "add_" + actions[i],
                   760, y, 100, 54, player.freePoints > 0);
    }
    drawButton(window, font, buttons, "Начать охоту", "start_game",
               760, 650, 310, 62, player.freePoints == 0);
}

void drawScene(sf::RenderWindow& window, const sf::Font& font, std::vector<Button>& buttons,
               const Player& player, const Scene* scene, const std::string& narrative,
               std::size_t scrollOffset) {
    drawTitle(window, font, "История и выбор");
    drawPanel(window, 32, 112, 300, 636);
    drawText(window, font, "ХАРАКТЕРИСТИКИ", 56, 138, 19, iceColor);
    drawText(window, font, "Сила       " + std::to_string(player.strength), 58, 190, 21);
    drawText(window, font, "Стужа      " + std::to_string(player.frostMagic), 58, 232, 21);
    drawText(window, font, "Ловкость   " + std::to_string(player.dexterity), 58, 274, 21);
    drawText(window, font, "ИНВЕНТАРЬ", 56, 342, 19, iceColor);
    float itemY = 390.0F;
    for (const auto& item : player.inventory) {
        if (item.second <= 0) continue;
        drawText(window, font, item.first + " × " + std::to_string(item.second), 58, itemY, 18);
        itemY += 34.0F;
    }
    drawText(window, font, "ESC — в меню", 58, 710, 15, mutedColor);

    drawPanel(window, 354, 112, 1054, 410);
    drawText(window, font, "ПОВЕСТВОВАНИЕ", 384, 138, 18, goldColor);
    const auto lines = wrapParagraphs(narrative, 96);
    constexpr std::size_t visibleLineCount = 12;
    const std::size_t maxOffset = lines.size() > visibleLineCount
                                      ? lines.size() - visibleLineCount : 0;
    const std::size_t firstLine = std::min(scrollOffset, maxOffset);
    const std::size_t lastLine = std::min(firstLine + visibleLineCount, lines.size());
    float textY = 180.0F;
    for (std::size_t i = firstLine; i < lastLine; ++i) {
        if (!lines[i].empty()) drawText(window, font, lines[i], 384, textY, 20);
        textY += 25.0F;
    }
    if (lines.size() > visibleLineCount) {
        drawText(window, font, "Прокрути колёсико мыши, чтобы читать дальше",
                 384, 496, 14, mutedColor);
    }

    drawPanel(window, 354, 540, 1054, 208);
    drawText(window, font, "ВЫБЕРИ ДЕЙСТВИЕ", 384, 552, 16, iceColor);
    if (scene == nullptr || scene->choices.empty()) {
        drawText(window, font, "На этом пока заканчивается доступный маршрут.",
                 384, 594, 19, textColor);
        drawButton(window, font, buttons, "В главное меню", "menu", 1080, 650, 280, 54);
        return;
    }

    const float gap = 12.0F;
    const std::size_t columns = scene->choices.size() > 2 ? 2 : 1;
    const float buttonWidth = columns == 1 ? 1000.0F : 494.0F;
    for (std::size_t i = 0; i < scene->choices.size(); ++i) {
        const Choice& choice = scene->choices[i];
        const bool available = meetsRequirements(player, choice.requirements);
        std::string label = std::to_string(i + 1) + ". " + choice.text;
        if (!choice.requirements.empty()) {
            label += available ? "  [" : "  [нужно: ";
            label += describeRequirements(choice.requirements) + "]";
        }
        drawButton(window, font, buttons, label,
                   "choice_" + std::to_string(i),
                   384.0F + static_cast<float>(i % columns) * (buttonWidth + gap),
                   580.0F + static_cast<float>(i / columns) * 66.0F,
                   buttonWidth, 58, available);
    }
}

} // namespace

int main() {
    sf::Font font;
    if (!loadFont(font)) {
        std::cerr << "Не нашёл шрифт с поддержкой кириллицы.\n";
        return 1;
    }

    const std::string windowTitle = "Ледяной трон";
    const sf::String unicodeTitle = sf::String::fromUtf8(windowTitle.begin(), windowTitle.end());
    sf::RenderWindow window(sf::VideoMode({windowWidth, windowHeight}), unicodeTitle);
    window.setFramerateLimit(60);
    window.setView(makeWindowView(window.getSize()));

    enum class Screen { menu, characterSetup, scene };
    Screen screen = Screen::menu;
    Player player;
    const Scene* currentScene = nullptr;
    std::string narrative;
    std::size_t scrollOffset = 0;
    std::vector<Button> buttons;

    while (window.isOpen()) {
        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) window.close();

            if (const auto* resized = event->getIf<sf::Event::Resized>()) {
                window.setView(makeWindowView(resized->size));
            }

            if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                if (key->code == sf::Keyboard::Key::Escape) {
                    // Escape возвращает в меню; закрытие остаётся отдельной кнопкой.
                    screen = Screen::menu;
                    currentScene = nullptr;
                    buttons.clear();
                }
                if (key->code == sf::Keyboard::Key::Enter && screen == Screen::menu) {
                    player = Player{};
                    screen = Screen::characterSetup;
                    buttons.clear();
                }
                if (key->code == sf::Keyboard::Key::Enter && currentScene != nullptr
                    && currentScene->choices.size() == 1 && screen == Screen::scene) {
                    const Choice& choice = currentScene->choices.front();
                    if (meetsRequirements(player, choice.requirements)) {
                        enterScene(choice.nextSceneId, player, currentScene, narrative, scrollOffset);
                    }
                }
            }

            if (const auto* wheel = event->getIf<sf::Event::MouseWheelScrolled>()) {
                const auto lines = wrapParagraphs(narrative, 96);
                if (wheel->delta < 0 && scrollOffset + 1 < lines.size()) ++scrollOffset;
                else if (wheel->delta > 0 && scrollOffset > 0) --scrollOffset;
            }

            if (const auto* click = event->getIf<sf::Event::MouseButtonPressed>()) {
                if (click->button != sf::Mouse::Button::Left) continue;
                const sf::Vector2f mouse = window.mapPixelToCoords(click->position);
                for (const Button& button : buttons) {
                    if (!button.enabled || !button.bounds.contains(mouse)) continue;
                    if (button.action == "quit") window.close();
                    else if (button.action == "new_game") {
                        player = Player{};
                        screen = Screen::characterSetup;
                        buttons.clear();
                    } else if (button.action == "start_game") {
                        screen = Screen::scene;
                        enterScene("narration_63", player, currentScene, narrative, scrollOffset);
                        buttons.clear();
                    } else if (button.action == "menu") {
                        screen = Screen::menu;
                        currentScene = nullptr;
                        buttons.clear();
                    } else if (button.action == "add_strength" && player.freePoints > 0) {
                        ++player.strength;
                        --player.freePoints;
                    } else if (button.action == "add_frost" && player.freePoints > 0) {
                        ++player.frostMagic;
                        --player.freePoints;
                    } else if (button.action == "add_dexterity" && player.freePoints > 0) {
                        ++player.dexterity;
                        --player.freePoints;
                    } else if (button.action.rfind("choice_", 0) == 0 && currentScene != nullptr) {
                        const std::size_t index = static_cast<std::size_t>(std::stoul(button.action.substr(7)));
                        if (index < currentScene->choices.size()) {
                            const Choice& choice = currentScene->choices[index];
                            if (meetsRequirements(player, choice.requirements)) {
                                for (const Requirement& cost : choice.costs) {
                                    if (cost.type == RequirementType::item) {
                                        player.inventory[cost.name] -= cost.amount;
                                    }
                                }
                                enterScene(choice.nextSceneId, player, currentScene,
                                           narrative, scrollOffset);
                            }
                        }
                    }
                    break;
                }
            }
        }

        window.clear(backgroundColor);
        buttons.clear();
        if (screen == Screen::menu) drawMenu(window, font, buttons);
        else if (screen == Screen::characterSetup) {
            drawCharacterSetup(window, font, buttons, player);
        } else {
            drawScene(window, font, buttons, player, currentScene, narrative, scrollOffset);
        }
        window.display();
    }

    return 0;
}
