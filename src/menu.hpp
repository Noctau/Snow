#pragma once
#include "world.hpp"
#include <string>
namespace snow {
struct Item {
  int id;
  std::wstring text;
  std::vector<Item> items{};
};
inline std::vector<Item> menu(const Settings &s, bool hasImage,
                              bool hasBadge = false) {
  auto options = [](int start, std::initializer_list<const wchar_t *> names) {
    std::vector<Item> v;
    for (auto n : names)
      v.push_back({start++, n});
    return v;
  };
  auto vehicles =
      options(Vehicle, {L"Трактор", L"Снегоход", L"Пингвин с лопатой"});
  vehicles.insert(vehicles.begin() + 1, {Vehicle + 4, L"Ретро-трактор"});
  vehicles.push_back({Vehicle + 5, L"Лис с метлой"});
  if (hasImage)
    vehicles.push_back({Vehicle + 3, L"Моя картинка"});
  vehicles.push_back({ChooseImage, L"Выбрать картинку…"});
  vehicles.push_back({ChooseBadge, L"Картинка на отвал…"});
  if (hasBadge)
    vehicles.push_back({RemoveBadge, L"Снять картинку с отвала"});
  return {{Pause, s.paused ? L"Возобновить снег" : L"Приостановить снег"},
          {0, L""},
          {0, L"Снегопад",
           options(Weather, {L"Лёгкий снег", L"Тихий снегопад", L"Метель"})},
          {0, L"Ветер", options(Wind, {L"Влево", L"Штиль", L"Вправо"})},
          {0, L"Курсор",
           options(Tool,
                   {L"Без инструмента", L"Смахивать снег", L"Катать снежки"})},
          {0, L"Зимняя сцена",
           options(Scene, {L"Только снег", L"Домик в елях", L"Полярный маяк",
                           L"Зимняя станция"})},
          {Lights, L"Гирлянды на окнах"},
          {0, L"Уборщик", std::move(vehicles)},
          {0,
           L"Действия",
           {{PlowNow, L"Выпустить уборщика"},
            {AddSnowman, L"Слепить снеговика"},
            {Clear, L"Убрать весь снег"}}},
          {0, L""},
          {0,
           L"Настройки",
           {{Power, L"Экономить заряд"},
            {Fullscreen, L"Скрывать в полном экране"},
            {AutoPlow, L"Автоматическая уборка"},
            {StartAtLogin, L"Запускать при входе"}}},
          {Help, L"Как пользоваться Snow"},
          {Quit, L"Завершить Snow"}};
}
inline const wchar_t *guide =
    L"Snow живёт в системном меню. Нажмите на снежинку, чтобы изменить погоду "
    L"или остановить снег.\n\n"
    L"Проведите курсором вдоль сугроба, чтобы смахнуть его. В режиме «Катать "
    L"снежки» прокатите курсор по сугробу или задержите его на готовом шаре. "
    L"Перенесите шар и задержитесь, чтобы поставить его в пунктирный контур. "
    L"Для броска поднимите снежок и резко взмахните курсором.\n\n"
    L"Снеговик получается из отдельной вертикальной башни ровно в три шара. "
    L"Ставьте шары рядом, чтобы строить стены. В режиме «Смахивать снег» "
    L"проведите по голове или основанию снеговика.\n\n"
    L"В «Зимней сцене» можно выбрать домик, маяк или станцию для свободной "
    L"части "
    L"рабочего стола. Меню «Действия» позволяет сразу увидеть уборщика или "
    L"снеговика.";
} // namespace snow
