#pragma once

#include <map>
#include <string>
#include <vector>

// Здесь я описываю общие данные игры, чтобы ими могли пользоваться оба интерфейса.
struct Player {
    int strength = 5;
    int frostMagic = 5;
    int dexterity = 5;
    int freePoints = 3;
    std::map<std::string, int> inventory{{"Обычная стрела", 2}};
};

enum class RequirementType { stat, item };
struct Requirement { RequirementType type; std::string name; int amount; };
struct Reward { std::string item; int amount; };
struct StatReward { std::string stat; int amount; };
struct Choice {
    std::string text;
    std::string nextSceneId;
    std::vector<Requirement> requirements;
    std::vector<Requirement> costs;
};
struct Scene {
    std::string id;
    std::vector<Choice> choices;
    std::vector<Reward> rewards;
    std::vector<StatReward> statRewards;
};
