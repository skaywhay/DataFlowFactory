#include "world.hpp"

#include <algorithm>
#include <cmath>
#include "theme.hpp"

namespace df {

World::World() {
    resetEmpty(28, 18);
}

void World::resetEmpty(int w, int h) {
    width = std::max(4, w);
    height = std::max(4, h);
    tiles.assign(static_cast<size_t>(width * height), Tile{});

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Tile& t = at(x, y);
            t.clearBuilding();
            t.ground = TileGround::Floor;
            t.floorVariant = static_cast<uint8_t>((x * 7 + y * 13 + (x ^ y)) % 4);
        }
    }

    allowed.fill(false);
    money = 300;
    spent = 0;
    researchPoints = 0;
    delivered.fill(0);
    totalDelivered = 0;
    ddosBlocked = 0;
    ddosPenalties = 0;
    ddosEvery = 0;

    powerGenKw = 0;
    powerDemandKw = 0;
    powerRatio = 1.0f;
    simTime = 0.0f;

    popups.clear();
    events = {};
    modifiers = {};
}

void World::allowAllBuildings() {
    for (size_t i = 1; i < static_cast<size_t>(BuildingType::Count); ++i) {
        allowed[i] = true;
    }
}

bool World::isBuildingAllowed(BuildingType bt) const {
    size_t idx = static_cast<size_t>(bt);
    if (idx == 0 || idx >= static_cast<size_t>(BuildingType::Count)) return false;
    return allowed[idx];
}

bool World::canPlace(int x, int y, BuildingType bt, std::string* reasonOut) const {
    if (!inBounds(x, y)) {
        if (reasonOut) *reasonOut = "Вне карты";
        return false;
    }
    if (bt == BuildingType::None) return false;
    if (!isBuildingAllowed(bt)) {
        if (reasonOut) *reasonOut = "Недоступно в этой смене";
        return false;
    }

    const Tile& t = at(x, y);
    if (t.ground == TileGround::Wall) {
        if (reasonOut) *reasonOut = "Здесь стойка";
        return false;
    }
    if (t.locked) {
        if (reasonOut) *reasonOut = "Нельзя изменить";
        return false;
    }

    const BuildingMeta& bm = buildingMeta(bt);
    if (bm.requiresResource && t.ground != TileGround::IspNode && t.ground != TileGround::ArchiveNode) {
        if (reasonOut) *reasonOut = "Ставится на ISP или Архив";
        return false;
    }

    if (t.type != BuildingType::None) {
        if (t.type == bt) {
            return true; // поворот уже стоящего здания бесплатен
        }
        if (isBeltLike(t.type) && isBeltLike(bt)) {
            if (t.type == BuildingType::Fiber && bt == BuildingType::Cable) {
                if (reasonOut) *reasonOut = "Клетка занята";
                return false;
            }
            int diff = bm.cost - buildingMeta(t.type).cost;
            if (diff > 0 && money < diff) {
                if (reasonOut) *reasonOut = "Недостаточно бюджета";
                return false;
            }
            return true;
        }
        if (reasonOut) *reasonOut = "Клетка занята";
        return false;
    }

    if (money < bm.cost) {
        if (reasonOut) *reasonOut = "Недостаточно бюджета";
        return false;
    }
    return true;
}

bool World::placeBuilding(int x, int y, BuildingType bt, Dir d, bool freePlacement, bool lockTile) {
    if (!inBounds(x, y) || bt == BuildingType::None) return false;
    if (!freePlacement && !canPlace(x, y, bt)) return false;

    Tile& t = at(x, y);
    if (!freePlacement && t.locked) return false;

    const BuildingMeta& bm = buildingMeta(bt);
    Dir finalDir = bm.rotatable ? d : Dir::North;

    if (t.type == bt) {
        if (bm.rotatable && t.dir != finalDir) {
            t.dir = finalDir;
            return true;
        }
        return false;
    }

    if (isBeltLike(t.type) && isBeltLike(bt)) {
        if (!freePlacement && t.type == BuildingType::Fiber && bt == BuildingType::Cable) {
            return false;
        }
        if (!freePlacement) {
            int diff = bm.cost - buildingMeta(t.type).cost;
            if (diff > 0 && money < diff) return false;
            money -= diff;
            spent = std::max(0, spent + diff);
        }
        t.type = bt;
        t.dir = finalDir;
        t.locked = lockTile;
        return true;
    }

    if (t.type != BuildingType::None) {
        if (!freePlacement) return false;
        t.clearBuilding();
    }

    if (!freePlacement) {
        money -= bm.cost;
        spent += bm.cost;
    }
    t.clearBuilding();
    t.type = bt;
    t.dir = finalDir;
    t.locked = lockTile;
    return true;
}

bool World::removeBuilding(int x, int y, bool refund) {
    if (!inBounds(x, y)) return false;
    Tile& t = at(x, y);
    if (t.type == BuildingType::None || t.locked) return false;
    if (refund) {
        int ret = buildingMeta(t.type).cost;
        money += ret;
        spent = std::max(0, spent - ret);
    }
    t.clearBuilding();
    return true;
}

int World::getBeltVisualBend(int x, int y) const {
    if (!inBounds(x, y)) return 0;
    const Tile& t = at(x, y);
    if (!isBeltLike(t.type)) return 0;

    auto feedsUs = [&](Dir side) -> bool {
        int nx = x + dirDx(side);
        int ny = y + dirDy(side);
        for (int hops = 0; hops < 4; ++hops) {
            if (!inBounds(nx, ny)) return false;
            const Tile& n = at(nx, ny);
            if (n.type == BuildingType::None) return false;
            if (n.type == BuildingType::Bridge) {
                nx += dirDx(side);
                ny += dirDy(side);
                continue;
            }
            if (n.type == BuildingType::Splitter) {
                return side != n.dir;
            }
            if (buildingMeta(n.type).rotatable) {
                return n.dir == oppositeDir(side);
            }
            return false;
        }
        return false;
    };

    Dir back  = oppositeDir(t.dir);
    Dir left  = rotateCCW(t.dir);
    Dir right = rotateCW(t.dir);

    bool fromBack  = feedsUs(back);
    bool fromLeft  = feedsUs(left);
    bool fromRight = feedsUs(right);

    if (!fromBack && fromLeft && !fromRight) return -1;
    if (!fromBack && !fromLeft && fromRight) return 1;
    return 0;
}

void World::spawnPenaltyPopup(int tx, int ty) {
    if (popups.size() >= 32) return;
    FloatingText ft;
    ft.x = (tx + 0.5f) * TILE_SIZE;
    ft.y = (ty + 0.2f) * TILE_SIZE;
    ft.vy = -18.0f;
    ft.life = 1.1f;
    ft.maxLife = 1.1f;
    ft.text = "−$5";
    ft.color = theme::danger;
    popups.push_back(std::move(ft));
}

bool World::tryAcceptPacket(int x, int y, Dir fromDir, PacketType pkt) {
    if (!inBounds(x, y) || pkt == PacketType::None) return false;
    Tile& t = at(x, y);
    if (t.type == BuildingType::None) return false;

    switch (t.type) {
        case BuildingType::Cable:
        case BuildingType::Fiber: {
            if (fromDir == t.dir) return false;
            if (t.slotIn.item == PacketType::None) {
                t.slotIn.item = pkt;
                t.slotIn.progress = 0.0f;
                t.slotIn.fromDir = fromDir;
                return true;
            }
            return false;
        }
        case BuildingType::Bridge: {
            if (fromDir == Dir::West || fromDir == Dir::East) {
                if (t.bridgeH.item == PacketType::None) {
                    t.bridgeH.item = pkt;
                    t.bridgeH.progress = 0.0f;
                    t.bridgeH.fromDir = fromDir;
                    return true;
                }
            } else {
                if (t.bridgeV.item == PacketType::None) {
                    t.bridgeV.item = pkt;
                    t.bridgeV.progress = 0.0f;
                    t.bridgeV.fromDir = fromDir;
                    return true;
                }
            }
            return false;
        }
        case BuildingType::Splitter: {
            if (fromDir != oppositeDir(t.dir)) return false;
            if (t.slotIn.item == PacketType::None) {
                t.slotIn.item = pkt;
                t.slotIn.progress = 0.0f;
                t.slotIn.fromDir = fromDir;
                return true;
            }
            return false;
        }
        case BuildingType::Merger: {
            if (fromDir == t.dir) return false;
            int idx = -1;
            if (fromDir == rotateCCW(t.dir)) idx = 0;
            else if (fromDir == oppositeDir(t.dir)) idx = 1;
            else if (fromDir == rotateCW(t.dir)) idx = 2;
            if (idx >= 0 && t.mergerIn[idx] == PacketType::None) {
                t.mergerIn[idx] = pkt;
                return true;
            }
            return false;
        }
        case BuildingType::Firewall: {
            if (fromDir == t.dir) return false;
            if (pkt != PacketType::Raw && pkt != PacketType::Ddos) return false;
            int& cnt = t.inBuf[static_cast<size_t>(pkt)];
            if (cnt < 4) { ++cnt; return true; }
            return false;
        }
        case BuildingType::Parser: {
            if (fromDir == t.dir) return false;
            if (pkt != PacketType::Http) return false;
            int& cnt = t.inBuf[static_cast<size_t>(pkt)];
            if (cnt < 4) { ++cnt; return true; }
            return false;
        }
        case BuildingType::Database: {
            if (fromDir == t.dir) return false;
            if (pkt != PacketType::Json) return false;
            int& cnt = t.inBuf[static_cast<size_t>(pkt)];
            if (cnt < 4) { ++cnt; return true; }
            return false;
        }
        case BuildingType::Crypto: {
            if (fromDir == t.dir) return false;
            if (pkt != PacketType::Http) return false;
            int& cnt = t.inBuf[static_cast<size_t>(pkt)];
            if (cnt < 4) { ++cnt; return true; }
            return false;
        }
        case BuildingType::AiCluster: {
            if (fromDir == t.dir) return false;
            if (pkt != PacketType::Sql && pkt != PacketType::Auth) return false;
            int& cnt = t.inBuf[static_cast<size_t>(pkt)];
            if (cnt < 4) { ++cnt; return true; }
            return false;
        }
        case BuildingType::ProdGateway: {
            t.activeHoldTimer = 0.6f;
            if (pkt == PacketType::Ddos) {
                money = std::max(0, money - 5);
                ++ddosPenalties;
                events.alertTriggered = true;
                spawnPenaltyPopup(x, y);
                return true;
            }
            money += packetMeta(pkt).moneyValue;
            delivered[static_cast<size_t>(pkt)]++;
            ++totalDelivered;
            return true;
        }
        case BuildingType::ResearchLab: {
            if (pkt == PacketType::Ddos) return false;
            int totalQueued = 0;
            for (int c : t.inBuf) totalQueued += c;
            if (totalQueued >= 6) return false;
            t.inBuf[static_cast<size_t>(pkt)]++;
            return true;
        }
        default:
            return false;
    }
}

bool World::tryPushToNeighbor(int x, int y, Dir outDir, PacketType pkt) {
    int nx = x + dirDx(outDir);
    int ny = y + dirDy(outDir);
    return tryAcceptPacket(nx, ny, oppositeDir(outDir), pkt);
}

void World::updatePowerAndCooling(float dt) {
    powerGenKw = 0;
    powerDemandKw = 0;

    for (auto& t : tiles) {
        t.cooledThisTick = false;
        if (t.type == BuildingType::None) continue;
        if (t.type == BuildingType::Cooler) {
            t.activeThisTick = false;
        }
        int p = buildingMeta(t.type).powerKw;
        if (p < 0) powerGenKw += (-p);
        else if (p > 0) powerDemandKw += p;
    }
    powerGenKw = static_cast<int>(std::round(static_cast<float>(powerGenKw) * modifiers.powerGenMult));

    if (powerDemandKw == 0) {
        powerRatio = 1.0f;
    } else if (powerGenKw >= powerDemandKw) {
        powerRatio = 1.0f;
    } else {
        powerRatio = std::clamp(static_cast<float>(powerGenKw) / static_cast<float>(powerDemandKw), 0.0f, 1.0f);
        if (powerGenKw > 0) {
            events.anyPowerShortage = true;
        }
    }

    if (powerRatio > 0.01f) {
        int coolR = std::clamp(modifiers.coolerRadius, 1, 4);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                Tile& cooler = at(x, y);
                if (cooler.type != BuildingType::Cooler) continue;
                cooler.activeThisTick = true;
                for (int dy = -coolR; dy <= coolR; ++dy) {
                    for (int dx = -coolR; dx <= coolR; ++dx) {
                        int nx = x + dx;
                        int ny = y + dy;
                        if (!inBounds(nx, ny)) continue;
                        Tile& target = at(nx, ny);
                        if (target.type != BuildingType::None && buildingMeta(target.type).heatPerSec > 0.0f) {
                            target.cooledThisTick = true;
                            target.temperature = std::max(18.0f, target.temperature - 22.0f * powerRatio * dt);
                        }
                    }
                }
            }
        }
    }

    const float ambient = modifiers.ambientTemp;
    for (auto& t : tiles) {
        if (t.type == BuildingType::None) {
            t.temperature = ambient;
            t.thermalEff = 1.0f;
            continue;
        }
        const BuildingMeta& bm = buildingMeta(t.type);
        if (t.activeThisTick && bm.heatPerSec > 0.0f) {
            t.temperature = std::min(95.0f, t.temperature + bm.heatPerSec * dt);
        } else {
            if (t.temperature > ambient) {
                t.temperature = std::max(ambient, t.temperature - 2.6f * dt);
            } else if (!t.cooledThisTick && t.temperature < ambient) {
                t.temperature = std::min(ambient, t.temperature + 1.5f * dt);
            }
        }

        if (bm.heatPerSec > 0.0f && t.temperature <= 30.0f && t.cooledThisTick) {
            t.thermalEff = 1.12f;
        } else if (t.temperature <= 75.0f) {
            t.thermalEff = 1.0f;
        } else {
            float frac = std::clamp((t.temperature - 75.0f) / 17.0f, 0.0f, 1.0f);
            t.thermalEff = 1.0f - frac * 0.65f;
            events.anyOverheat = true;
        }
    }
}

void World::updateMachines(float dt) {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Tile& t = at(x, y);
            if (t.type == BuildingType::None) continue;
            if (t.type != BuildingType::Cooler) {
                if (t.activeHoldTimer > 0.0f) {
                    t.activeHoldTimer = std::max(0.0f, t.activeHoldTimer - dt);
                    t.activeThisTick = true;
                } else {
                    t.activeThisTick = false;
                }
            }

            const BuildingMeta& bm = buildingMeta(t.type);
            float speedMult = powerRatio * t.thermalEff;

            if (t.outputItem != PacketType::None) {
                if (tryPushToNeighbor(x, y, t.dir, t.outputItem)) {
                    t.outputItem = PacketType::None;
                    t.stalledTimer = 0.0f;
                } else {
                    t.stalledTimer += dt;
                    if (t.stalledTimer >= 5.0f) {
                        events.anyOutputStalled = true;
                    }
                }
            } else {
                t.stalledTimer = 0.0f;
            }

            switch (t.type) {
                case BuildingType::Ingress: {
                    if (t.ground != TileGround::IspNode && t.ground != TileGround::ArchiveNode) break;
                    if (t.outputItem != PacketType::None) break;
                    if (speedMult <= 0.01f) break;

                    t.activeThisTick = true;
                    float baseCycle = (t.ground == TileGround::ArchiveNode) ? (bm.craftTime * 1.55f) : bm.craftTime;
                    float cycle = baseCycle / std::max(0.2f, modifiers.ingressRateMult);
                    t.craftProgress += (dt * speedMult) / cycle;
                    if (t.craftProgress >= 1.0f) {
                        t.craftProgress = 0.0f;
                        t.spawnCounter++;
                        if (t.ground == TileGround::ArchiveNode) {
                            t.outputItem = PacketType::Json;
                        } else {
                            bool isDdos = (ddosEvery > 0) && ((t.spawnCounter % static_cast<uint32_t>(ddosEvery)) == 0);
                            t.outputItem = isDdos ? PacketType::Ddos : PacketType::Raw;
                        }
                        if (tryPushToNeighbor(x, y, t.dir, t.outputItem)) {
                            t.outputItem = PacketType::None;
                        }
                    }
                    break;
                }
                case BuildingType::Firewall: {
                    if (t.outputItem != PacketType::None) break;
                    if (t.processingItem == PacketType::None) {
                        if (t.inBuf[static_cast<size_t>(PacketType::Ddos)] > 0) {
                            t.inBuf[static_cast<size_t>(PacketType::Ddos)]--;
                            t.processingItem = PacketType::Ddos;
                            t.craftProgress = 0.0f;
                        } else if (t.inBuf[static_cast<size_t>(PacketType::Raw)] > 0) {
                            t.inBuf[static_cast<size_t>(PacketType::Raw)]--;
                            t.processingItem = PacketType::Raw;
                            t.craftProgress = 0.0f;
                        }
                    }
                    if (t.processingItem != PacketType::None && speedMult > 0.01f) {
                        t.activeThisTick = true;
                        float baseCycle = (t.processingItem == PacketType::Ddos) ? (bm.craftTime * 0.65f) : bm.craftTime;
                        float cycle = baseCycle / std::max(0.2f, modifiers.firewallSpeedMult * modifiers.machineSpeedMult);
                        t.craftProgress += (dt * speedMult) / cycle;
                        if (t.craftProgress >= 1.0f) {
                            t.craftProgress = 0.0f;
                            if (t.processingItem == PacketType::Ddos) {
                                ++ddosBlocked;
                                money += 1;
                                events.ddosBlocked = true;
                            } else {
                                t.outputItem = PacketType::Http;
                                if (tryPushToNeighbor(x, y, t.dir, t.outputItem)) {
                                    t.outputItem = PacketType::None;
                                }
                            }
                            t.processingItem = PacketType::None;
                        }
                    }
                    break;
                }
                case BuildingType::Parser:
                case BuildingType::Database:
                case BuildingType::Crypto: {
                    PacketType inReq = (t.type == BuildingType::Database) ? PacketType::Json : PacketType::Http;
                    PacketType outPkt = (t.type == BuildingType::Parser) ? PacketType::Json
                                      : (t.type == BuildingType::Database) ? PacketType::Sql
                                      : PacketType::Auth;

                    if (t.outputItem != PacketType::None) break;
                    if (t.processingItem == PacketType::None) {
                        if (t.inBuf[static_cast<size_t>(inReq)] > 0) {
                            t.inBuf[static_cast<size_t>(inReq)]--;
                            t.processingItem = inReq;
                            t.craftProgress = 0.0f;
                        }
                    }
                    if (t.processingItem != PacketType::None && speedMult > 0.01f) {
                        t.activeThisTick = true;
                        float cycle = bm.craftTime / std::max(0.2f, modifiers.machineSpeedMult);
                        t.craftProgress += (dt * speedMult) / cycle;
                        if (t.craftProgress >= 1.0f) {
                            t.craftProgress = 0.0f;
                            t.processingItem = PacketType::None;
                            t.outputItem = outPkt;
                            if (tryPushToNeighbor(x, y, t.dir, t.outputItem)) {
                                t.outputItem = PacketType::None;
                            }
                        }
                    }
                    break;
                }
                case BuildingType::AiCluster: {
                    if (t.outputItem != PacketType::None) break;
                    if (t.processingItem == PacketType::None) {
                        if (t.inBuf[static_cast<size_t>(PacketType::Sql)] > 0 &&
                            t.inBuf[static_cast<size_t>(PacketType::Auth)] > 0) {
                            t.inBuf[static_cast<size_t>(PacketType::Sql)]--;
                            t.inBuf[static_cast<size_t>(PacketType::Auth)]--;
                            t.processingItem = PacketType::Ai;
                            t.craftProgress = 0.0f;
                        }
                    }
                    if (t.processingItem != PacketType::None && speedMult > 0.01f) {
                        t.activeThisTick = true;
                        float cycle = bm.craftTime / std::max(0.2f, modifiers.machineSpeedMult);
                        t.craftProgress += (dt * speedMult) / cycle;
                        if (t.craftProgress >= 1.0f) {
                            t.craftProgress = 0.0f;
                            t.processingItem = PacketType::None;
                            t.outputItem = PacketType::Ai;
                            if (tryPushToNeighbor(x, y, t.dir, t.outputItem)) {
                                t.outputItem = PacketType::None;
                            }
                        }
                    }
                    break;
                }
                case BuildingType::ResearchLab: {
                    if (t.processingItem == PacketType::None) {
                        for (int p = static_cast<int>(PacketType::Count) - 1; p >= 1; --p) {
                            if (t.inBuf[p] > 0) {
                                t.inBuf[p]--;
                                t.processingItem = static_cast<PacketType>(p);
                                t.craftProgress = 0.0f;
                                break;
                            }
                        }
                    }
                    if (t.processingItem != PacketType::None && speedMult > 0.01f) {
                        t.activeThisTick = true;
                        float cycle = 0.35f / std::max(0.2f, modifiers.machineSpeedMult);
                        t.craftProgress += (dt * speedMult) / cycle;
                        if (t.craftProgress >= 1.0f) {
                            t.craftProgress = 0.0f;
                            researchPoints += packetMeta(t.processingItem).rpValue;
                            t.processingItem = PacketType::None;
                        }
                    }
                    break;
                }
                case BuildingType::PowerUnit:
                    t.activeThisTick = true;
                    break;
                default:
                    break;
            }
        }
    }
}

void World::updateTransport(float dt) {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Tile& t = at(x, y);
            if (t.type == BuildingType::None) continue;

            const float speed = buildingMeta(t.type).beltSpeed;
            const float halfRate = speed * 2.0f;

            if (isBeltLike(t.type)) {
                if (t.slotOut.item != PacketType::None) {
                    t.slotOut.progress = std::min(1.0f, t.slotOut.progress + halfRate * dt);
                    if (t.slotOut.progress >= 1.0f) {
                        if (tryPushToNeighbor(x, y, t.dir, t.slotOut.item)) {
                            t.slotOut.item = PacketType::None;
                            t.slotOut.progress = 0.0f;
                        }
                    }
                }
                if (t.slotIn.item != PacketType::None) {
                    t.slotIn.progress = std::min(1.0f, t.slotIn.progress + halfRate * dt);
                    if (t.slotIn.progress >= 1.0f && t.slotOut.item == PacketType::None) {
                        t.slotOut.item = t.slotIn.item;
                        t.slotOut.fromDir = t.slotIn.fromDir;
                        t.slotOut.progress = 0.0f;
                        t.slotIn.item = PacketType::None;
                        t.slotIn.progress = 0.0f;
                    }
                }
            } else if (t.type == BuildingType::Bridge) {
                if (t.bridgeH.item != PacketType::None) {
                    t.bridgeH.progress = std::min(1.0f, t.bridgeH.progress + speed * dt);
                    if (t.bridgeH.progress >= 1.0f) {
                        Dir outD = oppositeDir(t.bridgeH.fromDir);
                        if (tryPushToNeighbor(x, y, outD, t.bridgeH.item)) {
                            t.bridgeH.item = PacketType::None;
                            t.bridgeH.progress = 0.0f;
                        }
                    }
                }
                if (t.bridgeV.item != PacketType::None) {
                    t.bridgeV.progress = std::min(1.0f, t.bridgeV.progress + speed * dt);
                    if (t.bridgeV.progress >= 1.0f) {
                        Dir outD = oppositeDir(t.bridgeV.fromDir);
                        if (tryPushToNeighbor(x, y, outD, t.bridgeV.item)) {
                            t.bridgeV.item = PacketType::None;
                            t.bridgeV.progress = 0.0f;
                        }
                    }
                }
            } else if (t.type == BuildingType::Splitter) {
                if (powerRatio > 0.01f && t.slotIn.item != PacketType::None) {
                    t.activeThisTick = true;
                    t.activeHoldTimer = 0.25f;
                    float effSpeed = speed * powerRatio;
                    t.slotIn.progress = std::min(1.0f, t.slotIn.progress + effSpeed * dt);
                    if (t.slotIn.progress >= 1.0f) {
                        std::array<Dir, 3> outs = {rotateCCW(t.dir), t.dir, rotateCW(t.dir)};
                        for (int attempt = 0; attempt < 3; ++attempt) {
                            int idx = (t.roundRobin + attempt) % 3;
                            if (tryPushToNeighbor(x, y, outs[idx], t.slotIn.item)) {
                                t.slotIn.item = PacketType::None;
                                t.slotIn.progress = 0.0f;
                                t.roundRobin = static_cast<uint8_t>((idx + 1) % 3);
                                break;
                            }
                        }
                    }
                }
            } else if (t.type == BuildingType::Merger) {
                if (powerRatio > 0.01f) {
                    bool hasPacket = (t.slotOut.item != PacketType::None) ||
                                     (t.mergerIn[0] != PacketType::None) ||
                                     (t.mergerIn[1] != PacketType::None) ||
                                     (t.mergerIn[2] != PacketType::None);
                    if (hasPacket) {
                        t.activeThisTick = true;
                        t.activeHoldTimer = 0.25f;
                    }
                    float effSpeed = speed * powerRatio;
                    if (t.slotOut.item != PacketType::None) {
                        t.slotOut.progress = std::min(1.0f, t.slotOut.progress + effSpeed * dt);
                        if (t.slotOut.progress >= 1.0f) {
                            if (tryPushToNeighbor(x, y, t.dir, t.slotOut.item)) {
                                t.slotOut.item = PacketType::None;
                                t.slotOut.progress = 0.0f;
                            }
                        }
                    }
                    if (t.slotOut.item == PacketType::None) {
                        for (int attempt = 0; attempt < 3; ++attempt) {
                            int idx = (t.roundRobin + attempt) % 3;
                            if (t.mergerIn[idx] != PacketType::None) {
                                t.slotOut.item = t.mergerIn[idx];
                                t.slotOut.progress = 0.0f;
                                t.mergerIn[idx] = PacketType::None;
                                t.roundRobin = static_cast<uint8_t>((idx + 1) % 3);
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
}

void World::updatePopups(float dt) {
    for (auto& p : popups) {
        p.y += p.vy * dt;
        p.life -= dt;
    }
    popups.erase(
        std::remove_if(popups.begin(), popups.end(), [](const FloatingText& p) { return p.life <= 0.0f; }),
        popups.end()
    );
}

void World::step(float dt) {
    simTime += dt;
    updatePowerAndCooling(dt);
    updateMachines(dt);
    updateTransport(dt);
    updatePopups(dt);
}

}
