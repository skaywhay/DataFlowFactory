#pragma once

#include <array>
#include <cstdint>
#include <raylib.h>

namespace df {

constexpr int TILE_SIZE = 32;

enum class Dir : uint8_t {
    North = 0,
    East  = 1,
    South = 2,
    West  = 3
};

inline int dirDx(Dir d) {
    switch (d) {
        case Dir::North: return 0;
        case Dir::East:  return 1;
        case Dir::South: return 0;
        case Dir::West:  return -1;
    }
    return 0;
}

inline int dirDy(Dir d) {
    switch (d) {
        case Dir::North: return -1;
        case Dir::East:  return 0;
        case Dir::South: return 1;
        case Dir::West:  return 0;
    }
    return 0;
}

inline Dir rotateCW(Dir d) {
    return static_cast<Dir>((static_cast<uint8_t>(d) + 1) & 3);
}

inline Dir rotateCCW(Dir d) {
    return static_cast<Dir>((static_cast<uint8_t>(d) + 3) & 3);
}

inline Dir oppositeDir(Dir d) {
    return static_cast<Dir>((static_cast<uint8_t>(d) + 2) & 3);
}

inline const char* dirNameRu(Dir d) {
    switch (d) {
        case Dir::North: return "Вверх";
        case Dir::East:  return "Вправо";
        case Dir::South: return "Вниз";
        case Dir::West:  return "Влево";
    }
    return "";
}

enum class TileGround : uint8_t {
    Floor       = 0,
    IspNode     = 1,
    ArchiveNode = 2,
    Wall        = 3
};

enum class PacketType : uint8_t {
    None  = 0,
    Raw   = 1,
    Ddos  = 2,
    Http  = 3,
    Json  = 4,
    Sql   = 5,
    Auth  = 6,
    Ai    = 7,
    Count = 8
};

struct PacketMeta {
    PacketType type;
    const char* code;
    const char* nameRu;
    Color color;
    int moneyValue;
    int rpValue;
};

inline const std::array<PacketMeta, static_cast<size_t>(PacketType::Count)>& getPacketTable() {
    static const std::array<PacketMeta, static_cast<size_t>(PacketType::Count)> table = {{
        {PacketType::None, "NONE", "Пусто",        {107, 115, 126, 255},  0,  0},
        {PacketType::Raw,  "RAW",  "Сырой трафик", {108, 155, 210, 255},  2,  1},
        {PacketType::Ddos, "DDOS", "DDoS-мусор",   {217, 101, 91, 255},  -5,  0},
        {PacketType::Http, "HTTP", "Чистый HTTP",  {95, 183, 194, 255},   4,  1},
        {PacketType::Json, "JSON", "JSON-пакет",   {125, 190, 132, 255},  8,  2},
        {PacketType::Sql,  "SQL",  "SQL-запись",   {217, 163, 90, 255},  15,  4},
        {PacketType::Auth, "AUTH", "Токен AUTH",   {169, 139, 214, 255}, 18,  5},
        {PacketType::Ai,   "AI",   "ИИ-ответ",     {232, 198, 106, 255}, 60, 12}
    }};
    return table;
}

inline const PacketMeta& packetMeta(PacketType t) {
    size_t idx = static_cast<size_t>(t);
    if (idx >= static_cast<size_t>(PacketType::Count)) idx = 0;
    return getPacketTable()[idx];
}

enum class BuildingType : uint8_t {
    None        = 0,
    Cable       = 1,
    Fiber       = 2,
    Bridge      = 3,
    Splitter    = 4,
    Merger      = 5,
    Ingress     = 6,
    Firewall    = 7,
    Parser      = 8,
    Database    = 9,
    Crypto      = 10,
    AiCluster   = 11,
    ProdGateway = 12,
    ResearchLab = 13,
    PowerUnit   = 14,
    Cooler      = 15,
    Count       = 16
};

struct BuildingMeta {
    BuildingType type;
    const char* shortName;
    const char* nameRu;
    const char* recipeRu;
    const char* descRu;
    int cost;
    int powerKw;        // > 0 потребление, < 0 генерация (кВт)
    float heatPerSec;
    float craftTime;    // сек/цикл (0 для не-обработчиков)
    float beltSpeed;    // клеток/сек
    bool rotatable;
    bool requiresResource;
};

inline const std::array<BuildingMeta, static_cast<size_t>(BuildingType::Count)>& getBuildingTable() {
    static const std::array<BuildingMeta, static_cast<size_t>(BuildingType::Count)> table = {{
        {BuildingType::None, "—", "Пусто", "", "", 0, 0, 0.0f, 0.0f, 0.0f, false, false},
        {BuildingType::Cable, "Кабель", "Витая пара", "1.4 пак/с",
         "Переносит пакеты по направлению стрелки. Зажмите ЛКМ и ведите, кабель повернёт сам.",
         4, 0, 0.0f, 0.0f, 1.4f, true, false},
        {BuildingType::Fiber, "Оптика", "Оптоволокно", "3.5 пак/с",
         "Быстрый канал передачи пакетов, в 2.5 раза быстрее обычного кабеля.",
         14, 0, 0.0f, 0.0f, 3.5f, true, false},
        {BuildingType::Bridge, "Мост", "Патч-мост", "Горизонталь и вертикаль",
         "Позволяет пересекать два кабеля без смешивания потоков.",
         18, 0, 0.0f, 0.0f, 2.0f, false, false},
        {BuildingType::Splitter, "Роутер", "Роутер", "1 вход -> 3 выхода",
         "Принимает пакет сзади и по очереди отдаёт на три доступные стороны.",
         25, 2, 0.0f, 0.0f, 2.2f, true, false},
        {BuildingType::Merger, "Свитч", "Сетевой свитч", "3 входа -> 1 выход",
         "Объединяет потоки с трёх сторон в один выход по очереди.",
         25, 2, 0.0f, 0.0f, 2.2f, true, false},
        {BuildingType::Ingress, "Порт", "Сетевой порт", "ISP или Архив",
         "Ставится на синие клетки ISP или зелёные клетки архива и забирает трафик.",
         35, 8, 0.0f, 0.95f, 0.0f, true, true},
        {BuildingType::Firewall, "Фаервол", "Фаервол", "RAW -> HTTP, сжигает DDoS",
         "Пропускает сырой трафик как HTTP и сжигает пакеты DDoS до того, как они попадут в Прод.",
         45, 10, 0.0f, 0.70f, 0.0f, true, false},
        {BuildingType::Parser, "Парсер", "Сервер-парсер", "HTTP -> JSON",
         "Разбирает чистый HTTP-трафик в структурированные пакеты JSON.",
         60, 14, 0.0f, 1.05f, 0.0f, true, false},
        {BuildingType::Database, "СУБД", "СУБД-стойка", "JSON -> SQL",
         "Пишет JSON в базу и выдаёт SQL. Сильно греется, выше 75°C замедляется.",
         95, 20, 6.2f, 1.30f, 0.0f, true, false},
        {BuildingType::Crypto, "Крипто", "Крипто-узел", "HTTP -> AUTH",
         "Подписывает чистый HTTP-трафик с ISP и выпускает токены авторизации AUTH.",
         120, 22, 6.5f, 1.40f, 0.0f, true, false},
        {BuildingType::AiCluster, "Кластер", "ИИ-кластер", "SQL + AUTH -> AI",
         "Собирает ответ из SQL и AUTH. Принимает оба типа с любых сторон кроме выхода.",
         240, 38, 9.5f, 1.75f, 0.0f, true, false},
        {BuildingType::ProdGateway, "Прод", "Прод-шлюз", "Принимает пакеты",
         "Шлюз, через который уходят ответы клиентам. Попадание DDoS даёт штраф.",
         70, 0, 0.0f, 0.0f, 0.0f, false, false},
        {BuildingType::ResearchLab, "R&D", "Лаборатория R&D", "Пакеты -> RP",
         "Считает метрики и начисляет очки исследований из любых чистых пакетов.",
         80, 12, 0.0f, 0.0f, 0.0f, false, false},
        {BuildingType::PowerUnit, "Питание", "Блок питания", "+65 кВт",
         "Подаёт 65 кВт в сеть серверной. Без питания оборудование останавливается.",
         55, -65, 0.0f, 0.0f, 0.0f, false, false},
        {BuildingType::Cooler, "Кулер", "Кулер", "Охлаждение 5×5",
         "Снимает тепло со стоек в квадрате 5×5 вокруг себя.",
         75, 12, 0.0f, 0.0f, 0.0f, false, false}
    }};
    return table;
}

inline const BuildingMeta& buildingMeta(BuildingType t) {
    size_t idx = static_cast<size_t>(t);
    if (idx >= static_cast<size_t>(BuildingType::Count)) idx = 0;
    return getBuildingTable()[idx];
}

inline bool isBeltLike(BuildingType t) {
    return t == BuildingType::Cable || t == BuildingType::Fiber;
}

}
