#include "freeplay.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace df {

namespace {

const char* perkTitleRu(FreeplayPerk p) {
    switch (p) {
        case FreeplayPerk::CpuOverclock:  return "Разгон серверов";
        case FreeplayPerk::HardwareDpi:   return "Аппаратный DPI";
        case FreeplayPerk::UpsBackup:     return "Резервный ИБП";
        case FreeplayPerk::LiquidCooling: return "Жидкое охлаждение";
        case FreeplayPerk::FastIngress:   return "Широкий канал";
        case FreeplayPerk::CashBonus:     return "Срочная премия";
    }
    return "";
}

const char* perkDescRu(FreeplayPerk p) {
    switch (p) {
        case FreeplayPerk::CpuOverclock:  return "Скорость серверов +12%";
        case FreeplayPerk::HardwareDpi:   return "Скорость фаерволов +25%";
        case FreeplayPerk::UpsBackup:     return "Генерация питания +15%";
        case FreeplayPerk::LiquidCooling: return "Зона кулеров +1 клетка";
        case FreeplayPerk::FastIngress:   return "Скорость портов +15%";
        case FreeplayPerk::CashBonus:     return "Дополнительно +$250 сразу";
    }
    return "";
}

const char* incidentWarningText(IncidentKind k) {
    switch (k) {
        case IncidentKind::TrafficSpike:
            return "Мониторинг: через 12 секунд пик нагрузки — порты пойдут почти вдвое быстрее.";
        case IncidentKind::RoyDdos:
            return "«Рой» снова на подходе. Через 12 секунд волна DDoS, проверь фаерволы.";
        case IncidentKind::PowerBrownout:
            return "На подстанции скачет напряжение. Через 12 секунд мощность просядет на 20%.";
        case IncidentKind::AcFailure:
            return "Чиллер в подвале встал. Через 12 секунд в зале станет 42 °C, следи за перегревом.";
        default:
            return "";
    }
}

const char* incidentStartText(IncidentKind k) {
    switch (k) {
        case IncidentKind::TrafficSpike:
            return "Пик нагрузки начался. Трафик ускорен на 30 секунд.";
        case IncidentKind::RoyDdos:
            return "привет, дежурный";
        case IncidentKind::PowerBrownout:
            return "Просадка питания: блоки выдают 80% мощности.";
        case IncidentKind::AcFailure:
            return "Сбой кондиционера: температура в зале 42 °C.";
        default:
            return "";
    }
}

}

uint32_t FreeplayState::nextRand() {
    if (rngState == 0) rngState = 0x51A247u;
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return rngState;
}

int FreeplayState::randRange(int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + static_cast<int>(nextRand() % static_cast<uint32_t>(hi - lo + 1));
}

const char* FreeplayState::incidentNameRu(IncidentKind k) {
    switch (k) {
        case IncidentKind::TrafficSpike:  return "Пик нагрузки";
        case IncidentKind::RoyDdos:       return "Волна «Роя»";
        case IncidentKind::PowerBrownout: return "Просадка питания";
        case IncidentKind::AcFailure:     return "Сбой кондиционера";
        default:                          return "";
    }
}

void FreeplayState::init(World& world, uint32_t seed) {
    rngState = (seed != 0) ? seed : 0x51A247u;

    contractsDone = 0;
    slaStrikes = 0;
    pickingContract = true;
    contractTimeLeft = 0.0f;
    baseDelivered.fill(0);
    baseResearch = 0;
    baseDdosPenalties = 0;

    permMachineMult = 1.0f;
    permFirewallMult = 1.0f;
    permPowerMult = 1.0f;
    permIngressMult = 1.0f;
    permCoolerRadius = 2;

    incidentKind = IncidentKind::None;
    incidentWarning = false;
    incidentTimer = 0.0f;
    nextIncidentCooldown = 45.0f;

    world.resetEmpty(34, 22);
    world.allowAllBuildings();
    world.money = 1400;
    world.ddosEvery = 5;

    for (int x = 0; x < world.width; ++x) {
        world.at(x, 0).ground = TileGround::Wall;
        world.at(x, world.height - 1).ground = TileGround::Wall;
    }
    for (int y = 0; y < world.height; ++y) {
        world.at(0, y).ground = TileGround::Wall;
        world.at(world.width - 1, y).ground = TileGround::Wall;
    }

    auto paintRect = [&](int x0, int y0, int w, int h, TileGround g) {
        for (int dy = 0; dy < h; ++dy) {
            for (int dx = 0; dx < w; ++dx) {
                if (world.inBounds(x0 + dx, y0 + dy)) {
                    world.at(x0 + dx, y0 + dy).ground = g;
                }
            }
        }
    };

    // Два канала ISP, два архива и пара несущих стоек в центре зала
    paintRect(2, 4, 3, 3, TileGround::IspNode);
    paintRect(2, 15, 3, 3, TileGround::IspNode);
    paintRect(2, 10, 2, 2, TileGround::ArchiveNode);
    paintRect(8, 18, 2, 2, TileGround::ArchiveNode);
    paintRect(15, 4, 1, 4, TileGround::Wall);
    paintRect(15, 14, 1, 4, TileGround::Wall);

    world.placeBuilding(30, 7, BuildingType::ProdGateway, Dir::North, true, true);
    world.placeBuilding(30, 14, BuildingType::ProdGateway, Dir::North, true, true);

    applyModifiersToWorld(world);
    generateChoices();
}

SlaContract FreeplayState::makeContract(int tier, int slot) {
    static const char* const clients[] = {
        "Банк «Север»", "Маркетплейс", "ИИ-стартап", "Медпортал",
        "Аналитика", "Финтех-шлюз", "Видеохостинг", "Госреестр"
    };

    SlaContract c;
    c.clientName = clients[static_cast<size_t>((nextRand() + static_cast<uint32_t>(slot) * 3u) % 8u)];

    // Подбираем награду-модификатор (жидкое охлаждение предлагаем, пока радиус < 4)
    std::array<FreeplayPerk, 6> perkPool = {
        FreeplayPerk::CpuOverclock, FreeplayPerk::HardwareDpi,
        FreeplayPerk::UpsBackup, FreeplayPerk::LiquidCooling,
        FreeplayPerk::FastIngress, FreeplayPerk::CashBonus
    };
    FreeplayPerk chosenPerk = perkPool[static_cast<size_t>((nextRand() + static_cast<uint32_t>(slot)) % perkPool.size())];
    if (chosenPerk == FreeplayPerk::LiquidCooling && permCoolerRadius >= 4) {
        chosenPerk = FreeplayPerk::CpuOverclock;
    }
    c.perk = chosenPerk;
    c.perkTitle = perkTitleRu(chosenPerk);
    c.perkDesc = perkDescRu(chosenPerk);

    int scale = tier;
    if (tier == 0) {
        if (slot == 0) {
            c.kind1 = ObjKind::Deliver; c.packet1 = PacketType::Http;
            c.target1 = 22; c.label1 = "HTTP в Прод";
            c.timeLimit = 145.0f; c.rewardMoney = 340;
        } else if (slot == 1) {
            c.kind1 = ObjKind::Deliver; c.packet1 = PacketType::Json;
            c.target1 = 18; c.label1 = "JSON в Прод";
            c.timeLimit = 150.0f; c.rewardMoney = 380;
        } else {
            c.kind1 = ObjKind::Deliver; c.packet1 = PacketType::Sql;
            c.target1 = 16; c.label1 = "SQL в Прод";
            c.timeLimit = 155.0f; c.rewardMoney = 420;
        }
    } else if (tier == 1) {
        if (slot == 0) {
            c.kind1 = ObjKind::Deliver; c.packet1 = PacketType::Json;
            c.target1 = 24; c.label1 = "JSON в Прод";
            c.kind2 = ObjKind::Research; c.packet2 = PacketType::None;
            c.target2 = 30; c.label2 = "Очки R&D";
            c.timeLimit = 135.0f; c.rewardMoney = 480;
        } else if (slot == 1) {
            c.kind1 = ObjKind::Deliver; c.packet1 = PacketType::Sql;
            c.target1 = 24; c.label1 = "SQL в Прод";
            c.timeLimit = 130.0f; c.rewardMoney = 460;
        } else {
            c.kind1 = ObjKind::Deliver; c.packet1 = PacketType::Auth;
            c.target1 = 18; c.label1 = "AUTH в Прод";
            c.timeLimit = 140.0f; c.rewardMoney = 520;
        }
    } else {
        int extra = std::min(scale - 2, 6);
        if (slot == 0) {
            c.kind1 = ObjKind::Deliver; c.packet1 = PacketType::Sql;
            c.target1 = 22 + extra * 5; c.label1 = "SQL в Прод";
            c.kind2 = ObjKind::Deliver; c.packet2 = PacketType::Auth;
            c.target2 = 16 + extra * 4; c.label2 = "AUTH в Прод";
            c.timeLimit = std::max(100.0f, 135.0f - extra * 4.0f);
            c.rewardMoney = 600 + extra * 60;
        } else if (slot == 1) {
            c.kind1 = ObjKind::Deliver; c.packet1 = PacketType::Ai;
            c.target1 = 12 + extra * 3; c.label1 = "AI в Прод";
            c.timeLimit = std::max(105.0f, 145.0f - extra * 4.0f);
            c.rewardMoney = 740 + extra * 80;
        } else {
            c.kind1 = ObjKind::Deliver; c.packet1 = PacketType::Auth;
            c.target1 = 22 + extra * 5; c.label1 = "AUTH в Прод";
            c.kind2 = ObjKind::Research; c.packet2 = PacketType::None;
            c.target2 = 40 + extra * 10; c.label2 = "Очки R&D";
            c.timeLimit = std::max(95.0f, 130.0f - extra * 4.0f);
            c.rewardMoney = 580 + extra * 60;
        }
    }

    return c;
}

void FreeplayState::generateChoices() {
    for (int i = 0; i < 3; ++i) {
        choices[static_cast<size_t>(i)] = makeContract(contractsDone, i);
    }
    // Гарантируем, что у трёх карточек разные названия клиентов
    if (choices[1].clientName == choices[0].clientName) choices[1].clientName = "Финтех-шлюз";
    if (choices[2].clientName == choices[0].clientName || choices[2].clientName == choices[1].clientName) {
        choices[2].clientName = "Госреестр";
    }
}

void FreeplayState::pickContract(World& world, int choiceIdx) {
    int idx = std::clamp(choiceIdx, 0, 2);
    activeContract = choices[static_cast<size_t>(idx)];
    contractTimeLeft = activeContract.timeLimit;
    baseDelivered = world.delivered;
    baseResearch = world.researchPoints;
    baseDdosPenalties = world.ddosPenalties;
    pickingContract = false;
    applyModifiersToWorld(world);
}

int FreeplayState::contractProgress1(const World& world) const {
    if (activeContract.kind1 == ObjKind::Deliver) {
        return std::max(0, world.delivered[static_cast<size_t>(activeContract.packet1)] -
                           baseDelivered[static_cast<size_t>(activeContract.packet1)]);
    }
    return std::max(0, world.researchPoints - baseResearch);
}

int FreeplayState::contractProgress2(const World& world) const {
    if (activeContract.target2 <= 0) return 0;
    if (activeContract.kind2 == ObjKind::Deliver) {
        return std::max(0, world.delivered[static_cast<size_t>(activeContract.packet2)] -
                           baseDelivered[static_cast<size_t>(activeContract.packet2)]);
    }
    return std::max(0, world.researchPoints - baseResearch);
}

int FreeplayState::contractDdosPenalties(const World& world) const {
    return std::max(0, world.ddosPenalties - baseDdosPenalties);
}

void FreeplayState::applyPerk(FreeplayPerk perk, World& world) {
    switch (perk) {
        case FreeplayPerk::CpuOverclock:
            permMachineMult = std::min(2.2f, permMachineMult + 0.12f);
            break;
        case FreeplayPerk::HardwareDpi:
            permFirewallMult = std::min(2.5f, permFirewallMult + 0.25f);
            break;
        case FreeplayPerk::UpsBackup:
            permPowerMult = std::min(2.0f, permPowerMult + 0.15f);
            break;
        case FreeplayPerk::LiquidCooling:
            permCoolerRadius = std::min(4, permCoolerRadius + 1);
            break;
        case FreeplayPerk::FastIngress:
            permIngressMult = std::min(2.2f, permIngressMult + 0.15f);
            break;
        case FreeplayPerk::CashBonus:
            world.money += 250;
            break;
    }
}

void FreeplayState::applyModifiersToWorld(World& world) const {
    WorldModifiers m;
    m.machineSpeedMult = permMachineMult;
    m.firewallSpeedMult = permFirewallMult;
    m.powerGenMult = permPowerMult;
    m.ingressRateMult = permIngressMult;
    m.coolerRadius = permCoolerRadius;
    m.ambientTemp = 24.0f;

    int baseDdos = (contractsDone >= 3) ? 4 : 5;
    if (incidentKind != IncidentKind::None && !incidentWarning) {
        switch (incidentKind) {
            case IncidentKind::TrafficSpike:
                m.ingressRateMult *= 1.75f;
                break;
            case IncidentKind::RoyDdos:
                baseDdos = 2;
                break;
            case IncidentKind::PowerBrownout:
                m.powerGenMult *= 0.80f;
                break;
            case IncidentKind::AcFailure:
                m.ambientTemp = 42.0f;
                break;
            default:
                break;
        }
    }

    world.modifiers = m;
    world.ddosEvery = baseDdos;
}

FreeplayUpdateResult FreeplayState::update(World& world, float dt) {
    FreeplayUpdateResult res;
    if (pickingContract || dt <= 0.0f) return res;

    // 1. Обновление живых инцидентов
    if (incidentKind == IncidentKind::None) {
        nextIncidentCooldown -= dt;
        if (nextIncidentCooldown <= 0.0f) {
            int pick = randRange(1, 4);
            incidentKind = static_cast<IncidentKind>(pick);
            incidentWarning = true;
            incidentTimer = 12.0f;
            res.hasChat = true;
            res.chatWho = Speaker::Palych;
            res.chatText = incidentWarningText(incidentKind);
        }
    } else {
        incidentTimer -= dt;
        if (incidentTimer <= 0.0f) {
            if (incidentWarning) {
                incidentWarning = false;
                incidentTimer = (incidentKind == IncidentKind::PowerBrownout) ? 25.0f : 30.0f;
                applyModifiersToWorld(world);
                res.hasChat = true;
                res.chatWho = (incidentKind == IncidentKind::RoyDdos) ? Speaker::Roy : Speaker::Palych;
                res.chatText = incidentStartText(incidentKind);
                res.playAlert = true;
            } else {
                incidentKind = IncidentKind::None;
                incidentWarning = false;
                nextIncidentCooldown = static_cast<float>(randRange(50, 70));
                applyModifiersToWorld(world);
                res.hasChat = true;
                res.chatWho = Speaker::Palych;
                res.chatText = "Инцидент закрыт, показатели в норме.";
            }
        }
    }

    // 2. Проверка выполнения контракта SLA
    bool done1 = (contractProgress1(world) >= activeContract.target1);
    bool done2 = (activeContract.target2 <= 0) || (contractProgress2(world) >= activeContract.target2);
    if (done1 && done2) {
        world.money += activeContract.rewardMoney;
        applyPerk(activeContract.perk, world);
        ++contractsDone;
        applyModifiersToWorld(world);
        generateChoices();
        pickingContract = true;

        res.contractCompleted = true;
        res.playVictory = true;
        res.hasChat = true;
        res.chatWho = Speaker::Palych;
        res.chatText = std::string("Контракт «") + activeContract.clientName +
                       "» закрыт. Модификатор: " + activeContract.perkTitle + ".";
        return res;
    }

    // 3. Проверка срыва контракта (таймер или 3 DDoS-штрафа)
    contractTimeLeft = std::max(0.0f, contractTimeLeft - dt);
    bool ddosBreach = (contractDdosPenalties(world) >= MAX_CONTRACT_DDOS);
    bool timeBreach = (contractTimeLeft <= 0.0f);
    if (ddosBreach || timeBreach) {
        ++slaStrikes;
        res.contractFailed = true;
        res.playAlert = true;
        if (slaStrikes >= MAX_STRIKES) {
            res.gameOver = true;
            return res;
        }
        generateChoices();
        pickingContract = true;
        res.hasChat = true;
        res.chatWho = Speaker::Palych;
        res.chatText = ddosBreach
            ? "Контракт сорван из-за DDoS. Нарушение SLA — выбирай следующий."
            : "Время контракта вышло. Нарушение SLA — бери следующий заказ.";
        return res;
    }

    return res;
}

std::string FreeplayState::activePerksSummary() const {
    std::string out;
    auto add = [&](const std::string& s) {
        if (!out.empty()) out += "  ·  ";
        out += s;
    };
    char buf[48];
    if (permMachineMult > 1.005f) {
        std::snprintf(buf, sizeof(buf), "Серверы +%d%%", static_cast<int>(std::round((permMachineMult - 1.0f) * 100.0f)));
        add(buf);
    }
    if (permFirewallMult > 1.005f) {
        std::snprintf(buf, sizeof(buf), "Фаерволы +%d%%", static_cast<int>(std::round((permFirewallMult - 1.0f) * 100.0f)));
        add(buf);
    }
    if (permPowerMult > 1.005f) {
        std::snprintf(buf, sizeof(buf), "Питание +%d%%", static_cast<int>(std::round((permPowerMult - 1.0f) * 100.0f)));
        add(buf);
    }
    if (permIngressMult > 1.005f) {
        std::snprintf(buf, sizeof(buf), "Порты +%d%%", static_cast<int>(std::round((permIngressMult - 1.0f) * 100.0f)));
        add(buf);
    }
    if (permCoolerRadius > 2) {
        int side = permCoolerRadius * 2 + 1;
        std::snprintf(buf, sizeof(buf), "Кулеры %d×%d", side, side);
        add(buf);
    }
    return out;
}

}
