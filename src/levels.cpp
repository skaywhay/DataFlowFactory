#include "levels.hpp"

#include <algorithm>

namespace df {

const std::vector<LevelDef>& allLevels() {
    static const std::vector<LevelDef> levels = []() {
        std::vector<LevelDef> list;
        list.reserve(8);

        // Смена 1: Первая смена
        {
            LevelDef l;
            l.number = 1;
            l.title = "Первая смена";
            l.clock = "23:10";
            l.summary = "Подключить питание, снять сырой трафик с канала провайдера и довести его кабелем до Прода.";
            l.isp = {{3, 7, 3, 3}};
            l.prods = {{20, 8}};
            l.startMoney = 300;
            l.allowed = {BuildingType::Cable, BuildingType::Ingress, BuildingType::PowerUnit};
            l.objectives = {{ObjKind::Deliver, PacketType::Raw, 10, "RAW в Прод"}};
            l.maxPenalties = -1;
            l.ddosEvery = 0;
            l.briefing = {
                {Speaker::Palych, "Здорово. Я Палыч, старший админ. Сегодня дежуришь один, я на связи в чате."},
                {Speaker::Palych, "Задача простая: трафик от провайдера должен доходить до Прода. Прод — это шлюз, через который мы отвечаем клиентам."},
                {Speaker::Palych, "Десять пакетов, и можешь идти пить чай."}
            };
            l.debrief = {
                {Speaker::Palych, "Нормально. Первый пакет всегда самый долгий."},
                {Speaker::Palych, "Завтра будет веселее: провайдер говорит, в сети кто-то шумит."}
            };
            l.tutorial = {
                {"Начнём с питания. Без него ни одна железка не включится.",
                 StepCond::Next, BuildingType::None, {0, 0, 0, 0}, Dir::East, PacketType::None, 0},
                {"Выбери «Питание» на панели снизу и поставь на любую свободную клетку.",
                 StepCond::PlacedAny, BuildingType::PowerUnit, {0, 0, 0, 0}, Dir::North, PacketType::None, 0},
                {"Теперь сетевой порт. Он ставится только на синие клетки ISP. Поставь его на подсвеченную клетку выходом вправо, R поворачивает.",
                 StepCond::PlacedAt, BuildingType::Ingress, {5, 8, 1, 1}, Dir::East, PacketType::None, 0},
                {"Протяни кабель от порта до Прода. Зажми левую кнопку мыши и веди, кабель сам повернёт куда нужно.",
                 StepCond::Delivered, BuildingType::Cable, {6, 8, 14, 1}, Dir::East, PacketType::Raw, 1},
                {"Пошло. Дождись десяти пакетов. Правая кнопка сносит постройку и возвращает деньги.",
                 StepCond::Final, BuildingType::None, {0, 0, 0, 0}, Dir::East, PacketType::None, 0}
            };
            list.push_back(std::move(l));
        }

        // Смена 2: Шум в канале
        {
            LevelDef l;
            l.number = 2;
            l.title = "Шум в канале";
            l.clock = "00:20";
            l.summary = "Отфильтровать DDoS-трафик фаерволом, чтобы до Прода доходил только чистый HTTP.";
            l.isp = {{3, 7, 3, 3}};
            l.prods = {{22, 8}};
            l.walls = {{13, 1, 1, 5}, {13, 11, 1, 6}};
            l.startMoney = 350;
            l.allowed = {BuildingType::Cable, BuildingType::Ingress, BuildingType::Firewall, BuildingType::PowerUnit};
            l.objectives = {{ObjKind::Deliver, PacketType::Http, 25, "HTTP в Прод"}};
            l.maxPenalties = 3;
            l.ddosEvery = 4;
            l.briefing = {
                {Speaker::Palych, "Помнишь, я говорил про шум. Вот он."},
                {Speaker::Palych, "Кто-то гонит на нас мусорный трафик. Красные пакеты — DDoS. Если такой дойдёт до Прода, клиенты увидят ошибку, а мы получим штраф."},
                {Speaker::Palych, "Больше трёх штрафов за смену, и меня вызовут к директору. Не надо так."}
            };
            l.debrief = {
                {Speaker::Palych, "Отбились."},
                {Speaker::Palych, "В логах мелькает одна и та же подпись. Называют себя «Рой». Пока просто шпана."}
            };
            l.tutorial = {
                {"Красные пакеты надо отсекать до Прода. Для этого есть фаервол.",
                 StepCond::Next, BuildingType::None, {0, 0, 0, 0}, Dir::East, PacketType::None, 0},
                {"Поставь фаервол на пути кабеля. Выход по стрелке, вход с любой другой стороны. Он сжигает DDoS, а сырой трафик превращает в HTTP.",
                 StepCond::PlacedAny, BuildingType::Firewall, {0, 0, 0, 0}, Dir::East, PacketType::None, 0},
                {"Соедини выход фаервола с Продом.",
                 StepCond::Delivered, BuildingType::Cable, {0, 0, 0, 0}, Dir::East, PacketType::Http, 1},
                {"Голубые пакеты — это HTTP. Нужно двадцать пять.",
                 StepCond::Final, BuildingType::None, {0, 0, 0, 0}, Dir::East, PacketType::None, 0}
            };
            list.push_back(std::move(l));
        }

        // Смена 3: Разбор полётов
        {
            LevelDef l;
            l.number = 3;
            l.title = "Разбор полётов";
            l.clock = "01:05";
            l.summary = "Собрать цепочку «Фаервол → Парсер» и обойти ряд старых стоек по центру зала.";
            l.isp = {{3, 4, 3, 3}};
            l.prods = {{23, 12}};
            l.walls = {{1, 9, 18, 1}};
            l.startMoney = 450;
            l.allowed = {
                BuildingType::Cable, BuildingType::Ingress, BuildingType::Firewall,
                BuildingType::Parser, BuildingType::PowerUnit
            };
            l.objectives = {{ObjKind::Deliver, PacketType::Json, 20, "JSON в Прод"}};
            l.maxPenalties = 3;
            l.ddosEvery = 4;
            l.briefing = {
                {Speaker::Palych, "Голый HTTP никому не нужен. Клиентское приложение ждёт JSON."},
                {Speaker::Palych, "Парсер разбирает HTTP в JSON. Ставишь после фаервола, и всё."},
                {Speaker::Palych, "Посередине ряд старых стоек. Двигать их нельзя, обходи."}
            };
            l.debrief = {
                {Speaker::Palych, "Аккуратно проложено. Я бы сделал так же, только на час позже."}
            };
            list.push_back(std::move(l));
        }

        // Смена 4: Отчёт для инвестора
        {
            LevelDef l;
            l.number = 4;
            l.title = "Отчёт для инвестора";
            l.clock = "02:30";
            l.summary = "Разделить поток JSON роутером между Продом и лабораторией R&D.";
            l.isp = {{3, 7, 3, 3}};
            l.prods = {{24, 4}};
            l.startMoney = 600;
            l.allowed = {
                BuildingType::Cable, BuildingType::Splitter, BuildingType::Ingress,
                BuildingType::Firewall, BuildingType::Parser, BuildingType::ResearchLab,
                BuildingType::PowerUnit
            };
            l.objectives = {
                {ObjKind::Deliver, PacketType::Json, 20, "JSON в Прод"},
                {ObjKind::Research, PacketType::None, 30, "Очки R&D"}
            };
            l.maxPenalties = 3;
            l.ddosEvery = 4;
            l.briefing = {
                {Speaker::Palych, "Завтра приходит инвестор. Ему нужны не только ответы клиентам, но и аналитика."},
                {Speaker::Palych, "Лаборатория R&D считает метрики из любых чистых пакетов (кроме DDoS). Поток придётся делить: роутер раскидывает пакеты по очереди на три выхода."},
                {Speaker::Palych, "Двадцать JSON в Прод и тридцать очков исследований."}
            };
            l.debrief = {
                {Speaker::Palych, "Инвестор кивнул. У них это считается восторгом."}
            };
            list.push_back(std::move(l));
        }

        // Смена 5: Жара
        {
            LevelDef l;
            l.number = 5;
            l.title = "Жара";
            l.clock = "03:15";
            l.summary = "Записать поток из архива в СУБД, удержать температуру кулером и уложиться в лимит питания.";
            l.archive = {{4, 7, 2, 3}};
            l.prods = {{22, 8}};
            l.startMoney = 700;
            l.allowed = {
                BuildingType::Cable, BuildingType::Splitter, BuildingType::Merger,
                BuildingType::Ingress, BuildingType::Database, BuildingType::PowerUnit,
                BuildingType::Cooler
            };
            l.objectives = {{ObjKind::Deliver, PacketType::Sql, 20, "SQL в Прод"}};
            l.maxPenalties = -1;
            l.ddosEvery = 0;
            l.briefing = {
                {Speaker::Palych, "Берём заказ на хранение данных. Зелёные клетки слева — архив: обычный сетевой порт на них сразу выдаёт готовый JSON без DDoS и парсера."},
                {Speaker::Palych, "СУБД греется. Выше 75 градусов начинает тормозить. Кулер охлаждает всё в квадрате пять на пять."},
                {Speaker::Palych, "И следи за питанием: блок даёт 65 киловатт, база ест 20."}
            };
            l.tutorial = {
                {"Ставь сетевой порт на зелёные клетки архива — он сразу даёт готовый JSON без DDoS. Дальше кабель в СУБД, рядом кулер, и в Прод.",
                 StepCond::Final, BuildingType::None, {0, 0, 0, 0}, Dir::East, PacketType::None, 0}
            };
            l.debrief = {
                {Speaker::Palych, "Кондиционер в подвале тоже я чинил. Так что жара у нас семейное."}
            };
            list.push_back(std::move(l));
        }

        // Смена 6: Крест-накрест
        {
            LevelDef l;
            l.number = 6;
            l.title = "Крест-накрест";
            l.clock = "04:00";
            l.summary = "Протащить потоки JSON и SQL из двух архивов через проход шириной в одну клетку с помощью оптики, свитча и моста.";
            l.archive = {{2, 3, 1, 2}, {2, 13, 1, 2}};
            l.prods = {{24, 3}, {24, 14}};
            l.walls = {{12, 1, 1, 8}, {12, 10, 1, 7}};
            l.startMoney = 900;
            l.allowed = {
                BuildingType::Cable, BuildingType::Fiber, BuildingType::Bridge,
                BuildingType::Splitter, BuildingType::Merger, BuildingType::Ingress,
                BuildingType::Database, BuildingType::PowerUnit, BuildingType::Cooler
            };
            l.objectives = {
                {ObjKind::Deliver, PacketType::Json, 25, "JSON в Прод"},
                {ObjKind::Deliver, PacketType::Sql, 25, "SQL в Прод"}
            };
            l.maxPenalties = -1;
            l.ddosEvery = 0;
            l.briefing = {
                {Speaker::Palych, "Подключили второй архив. Беда в том, что к Продам ведёт одна узкая дверь в ряду стоек."},
                {Speaker::Palych, "Два потока можно слить свитчем, а если кабели надо пересечь, ставь мост. Он пропускает горизонталь и вертикаль, не смешивая."},
                {Speaker::Palych, "Нужно по двадцать пять JSON и SQL. Выдали оптоволокно, оно в два с половиной раза быстрее."}
            };
            l.debrief = {
                {Speaker::Palych, "Я бы там всё перепаял. Но работает, значит не трогаем."}
            };
            list.push_back(std::move(l));
        }

        // Смена 7: Ключи от двери
        {
            LevelDef l;
            l.number = 7;
            l.title = "Ключи от двери";
            l.clock = "05:20";
            l.summary = "Наладить параллельный выпуск токенов AUTH и записей SQL под присмотром «Роя».";
            l.isp = {{3, 3, 3, 3}};
            l.archive = {{3, 12, 3, 3}};
            l.prods = {{24, 8}};
            l.startMoney = 1200;
            l.allowed = {
                BuildingType::Cable, BuildingType::Fiber, BuildingType::Bridge,
                BuildingType::Splitter, BuildingType::Merger, BuildingType::Ingress,
                BuildingType::Firewall, BuildingType::Parser, BuildingType::Database,
                BuildingType::Crypto, BuildingType::PowerUnit, BuildingType::Cooler
            };
            l.objectives = {
                {ObjKind::Deliver, PacketType::Auth, 15, "AUTH в Прод"},
                {ObjKind::Deliver, PacketType::Sql, 15, "SQL в Прод"}
            };
            l.maxPenalties = 3;
            l.ddosEvery = 4;
            l.briefing = {
                {Speaker::Palych, "«Рой» подбирает пароли к клиентским аккаунтам. Нужна авторизация."},
                {Speaker::Palych, "Крипто-узел подписывает чистый HTTP с ISP и выдаёт токены AUTH. Базу питай с архива или парсера, нужны оба потока."},
                {Speaker::Roy, "мы видим ваш подвал"},
                {Speaker::Palych, "Не обращай внимания. Пишут всем подряд."}
            };
            l.debrief = {
                {Speaker::Palych, "Токены выдаются, пароли больше не подбираются. «Рой» затих. Мне это не нравится."}
            };
            list.push_back(std::move(l));
        }

        // Смена 8: Запуск
        {
            LevelDef l;
            l.number = 8;
            l.title = "Запуск";
            l.clock = "06:00";
            l.summary = "Собрать конвейер для ИИ-кластера (SQL + AUTH -> AI) и выдержать волну атаки «Роя» перед открытием продукта.";
            l.isp = {{3, 3, 3, 3}};
            l.archive = {{3, 12, 2, 2}};
            l.prods = {{24, 8}};
            l.startMoney = 1800;
            l.allowed = {
                BuildingType::Cable, BuildingType::Fiber, BuildingType::Bridge,
                BuildingType::Splitter, BuildingType::Merger, BuildingType::Ingress,
                BuildingType::Firewall, BuildingType::Parser, BuildingType::Database,
                BuildingType::Crypto, BuildingType::AiCluster,
                BuildingType::PowerUnit, BuildingType::Cooler
            };
            l.objectives = {{ObjKind::Deliver, PacketType::Ai, 25, "AI в Прод"}};
            l.maxPenalties = 5;
            l.ddosEvery = 4;
            l.briefing = {
                {Speaker::Palych, "Сегодня запуск. В восемь утра продукт открывают для всех."},
                {Speaker::Palych, "ИИ-кластер собирает ответ из SQL и AUTH. Самое дорогое, что у нас есть, и самое горячее."},
                {Speaker::Palych, "«Рой» обещал прийти. Фаерволы держи наготове."}
            };
            l.events = {
                {75.0f, 5, PacketType::Ai, {Speaker::Palych, "Вижу рост трафика с их подсетей. Сейчас начнётся."}, -1},
                {85.0f, 8, PacketType::Ai, {Speaker::Roy, "доброе утро"}, 2},
                {135.0f, 18, PacketType::Ai, {Speaker::Palych, "Отбились. Дальше обычный поток."}, 4}
            };
            l.debrief = {
                {Speaker::Palych, "Восемь ноль-ноль. Продукт открыт, всё отвечает."},
                {Speaker::Palych, "Восемь смен, и ни разу не позвал меня ночью. Это высшая оценка, которую я ставлю."}
            };
            list.push_back(std::move(l));
        }

        return list;
    }();
    return levels;
}

const std::vector<const char*>& endingLines() {
    static const std::vector<const char*> lines = {
        "Утром в подвал спускается директор с пирожными.",
        "Палыч впервые за три года уходит в отпуск.",
        "«Рой» переключился на кого-то другого.",
        "Серверная работает. Дежурный теперь ты."
    };
    return lines;
}

const char* hintOverheat() {
    return "Стойка перегревается и тормозит. Поставь рядом кулер.";
}

const char* hintPowerShortage() {
    return "Питания не хватает, всё работает вполсилы. Нужен ещё блок питания.";
}

const char* hintFirstPenalty() {
    return "DDoS дошёл до Прода. Проверь, что весь трафик с ISP идёт через фаервол.";
}

const char* hintOutputStalled() {
    return "Одна из машин стоит: ей некуда отдавать пакеты.";
}

void loadLevel(World& world, const LevelDef& lvl) {
    world.resetEmpty(lvl.width, lvl.height);
    world.money = lvl.startMoney;
    world.ddosEvery = lvl.ddosEvery;

    for (int x = 0; x < lvl.width; ++x) {
        world.at(x, 0).ground = TileGround::Wall;
        world.at(x, lvl.height - 1).ground = TileGround::Wall;
    }
    for (int y = 0; y < lvl.height; ++y) {
        world.at(0, y).ground = TileGround::Wall;
        world.at(lvl.width - 1, y).ground = TileGround::Wall;
    }

    auto paintRect = [&](const FeatureRect& r, TileGround g) {
        for (int dy = 0; dy < r.h; ++dy) {
            for (int dx = 0; dx < r.w; ++dx) {
                int x = r.x + dx;
                int y = r.y + dy;
                if (world.inBounds(x, y)) {
                    world.at(x, y).ground = g;
                }
            }
        }
    };

    for (const auto& r : lvl.isp) paintRect(r, TileGround::IspNode);
    for (const auto& r : lvl.archive) paintRect(r, TileGround::ArchiveNode);
    for (const auto& r : lvl.walls) paintRect(r, TileGround::Wall);

    for (BuildingType bt : lvl.allowed) {
        size_t idx = static_cast<size_t>(bt);
        if (idx > 0 && idx < world.allowed.size()) {
            world.allowed[idx] = true;
        }
    }

    for (const auto& p : lvl.prods) {
        world.placeBuilding(p.first, p.second, BuildingType::ProdGateway, Dir::North, true, true);
    }
}

int objectiveCurrent(const World& world, const Objective& obj) {
    if (obj.kind == ObjKind::Deliver) {
        return world.delivered[static_cast<size_t>(obj.packet)];
    }
    return world.researchPoints;
}

bool evaluateObjectives(const World& world, const LevelDef& lvl) {
    if (lvl.objectives.empty()) return false;
    for (const auto& obj : lvl.objectives) {
        if (objectiveCurrent(world, obj) < obj.target) return false;
    }
    return true;
}

bool isLevelFailed(const World& world, const LevelDef& lvl) {
    if (lvl.maxPenalties < 0) return false;
    return world.ddosPenalties > lvl.maxPenalties;
}

bool isTutorialStepSatisfied(const World& world, const TutorialStep& step) {
    switch (step.cond) {
        case StepCond::Next:
        case StepCond::Final:
            return false; // переключается вручную или завершается с концом смены
        case StepCond::PlacedAny: {
            for (const auto& t : world.tiles) {
                if (t.type == step.building && !t.locked) return true;
            }
            return false;
        }
        case StepCond::PlacedAt: {
            int x0 = static_cast<int>(step.area.x);
            int y0 = static_cast<int>(step.area.y);
            int w  = std::max(1, static_cast<int>(step.area.width));
            int h  = std::max(1, static_cast<int>(step.area.height));
            for (int y = y0; y < y0 + h; ++y) {
                for (int x = x0; x < x0 + w; ++x) {
                    if (!world.inBounds(x, y)) continue;
                    const Tile& t = world.at(x, y);
                    if (t.type == step.building &&
                        (!buildingMeta(step.building).rotatable || t.dir == step.dir)) {
                        return true;
                    }
                }
            }
            return false;
        }
        case StepCond::Delivered: {
            return world.delivered[static_cast<size_t>(step.packet)] >= step.count;
        }
    }
    return false;
}

}
