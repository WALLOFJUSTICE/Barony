/*-------------------------------------------------------------------------------

BARONY
File: actsummontrap.cpp
Desc: behavior function for summoning trap

Copyright 2013-2016 (c) Turning Wheel LLC, all rights reserved.
See LICENSE for details.

-------------------------------------------------------------------------------*/

#include "main.hpp"
#include "game.hpp"
#include "stat.hpp"
#include "entity.hpp"
#include "items.hpp"
#include "monster.hpp"
#include "net.hpp"
#include "collision.hpp"
#include "magic/magic.hpp"
#include "engine/audio/sound.hpp"
#include "player.hpp"
#include "mod_tools.hpp"

#define SUMMONTRAP_MONSTER my->skill[0]
#define SUMMONTRAP_COUNT my->skill[1]
#define SUMMONTRAP_INTERVAL my->skill[2]
#define SUMMONTRAP_SPAWNCYCLES my->skill[3]
#define SUMMONTRAP_POWERTODISABLE my->skill[4]
#define SUMMONTRAP_FAILURERATE my->skill[5]
#define SUMMONTRAP_FIRED my->skill[6]
#define SUMMONTRAP_INITIALIZED my->skill[7]
#define SUMMONTRAP_TICKS_TO_FIRE my->skill[8]
#define SUMMONTRAP_SPAWN_IN_PLAYER_PROXIMITY my->skill[9]
#define SUMMONTRAP_SETALLEGIANCE my->skill[10]
#define SUMMONTRAP_NODROPITEMS my->skill[11]

SummonTrapStorage summon_trap_storage;

void SummonTrapStorage::reset()
{
	for ( auto& pair : summon_pool )
	{
		for ( auto& ptr : pair.second )
		{
			delete ptr;
			ptr = nullptr;
		}
	}
	summon_pool.clear();
	uidToPool.clear();
}

void SummonTrapStorage::init()
{
	reset();
}

Stat* SummonTrapStorage::pickStat(Uint32 uid, BaronyRNG& rng)
{
	if ( uidToPool.find(uid) != uidToPool.end() )
	{
		if ( summon_pool.find(uidToPool[uid]) != summon_pool.end() )
		{
			if ( summon_pool[uidToPool[uid]].size() )
			{
				int pick = rng.rand() % summon_pool[uidToPool[uid]].size();
				return summon_pool[uidToPool[uid]][pick];
			}
		}
	}

	return nullptr;
}

void actSummonTrap(Entity* my)
{
	if ( !my || (SUMMONTRAP_INITIALIZED && SUMMONTRAP_FIRED) )
	{
		return;
	}

	Entity* foundTriggerEntity = nullptr;
	if ( SUMMONTRAP_SPAWN_IN_PLAYER_PROXIMITY > 0 && !SUMMONTRAP_FIRED )
	{
		if ( ticks % TICKS_PER_SECOND == 0 || SUMMONTRAP_TICKS_TO_FIRE > 0 )
		{
			auto entLists = TileEntityList.getEntitiesWithinRadiusAroundEntity(my, SUMMONTRAP_SPAWN_IN_PLAYER_PROXIMITY);
			for ( std::vector<list_t*>::iterator it = entLists.begin(); it != entLists.end() && !foundTriggerEntity; ++it )
			{
				list_t* currentList = *it;
				node_t* node;
				for ( node = currentList->first; node != nullptr; node = node->next )
				{
					Entity* entity = (Entity*)node->element;
					if ( entity && (entity->behavior == &actPlayer || (entity->behavior == &actMonster && entity->monsterAllyGetPlayerLeader())) )
					{
						real_t tangent = atan2(entity->y - my->y, entity->x - my->x);
						lineTraceTarget(my, my->x, my->y, tangent, 32.0, 0, false, entity);
						if ( hit.entity == entity )
						{
							foundTriggerEntity = entity;
							break;
						}
					}
				}
			}
		}
	}

	// received on signal
	if ( foundTriggerEntity || ((my->skill[28] == 2 && !SUMMONTRAP_POWERTODISABLE) || my->skill[28] == 1 && SUMMONTRAP_POWERTODISABLE) )
	{
		if ( SUMMONTRAP_TICKS_TO_FIRE > 0 )
		{
			--SUMMONTRAP_TICKS_TO_FIRE;
		}

		// if the time interval between between spawns is reached, or if the mechanism is switched on for the first time.
		if ( SUMMONTRAP_TICKS_TO_FIRE == 0 || !SUMMONTRAP_INITIALIZED )
		{
			SUMMONTRAP_TICKS_TO_FIRE = (TICKS_PER_SECOND * SUMMONTRAP_INTERVAL);

			if ( !SUMMONTRAP_FIRED && SUMMONTRAP_SPAWNCYCLES > 0 )
			{
				auto& rng = my->entity_rng ? *my->entity_rng : local_rng;

				bool useCustomMonsters = monsterCurveCustomManager.curveExistsForCurrentMapName(map.name);
				bool fixedCustomMonster = true;
				Monster customMonsterType = NOTHING;
				bool pickedRandomMonsters = (SUMMONTRAP_MONSTER == -1);

				if ( SUMMONTRAP_MONSTER > 0 && SUMMONTRAP_MONSTER < NUMMONSTERS )
				{
					// spawn the monster given to the trap.
				}
				else if ( SUMMONTRAP_MONSTER == 0 || SUMMONTRAP_MONSTER >= NUMMONSTERS )
				{
					// spawn the monster scaled to current level.
					if ( useCustomMonsters )
					{
						fixedCustomMonster = false;
						customMonsterType = static_cast<Monster>(monsterCurveCustomManager.rollMonsterFromCurve(map.name));
					}
					else
					{
						SUMMONTRAP_MONSTER = monsterCurve(currentlevel);
					}
				}
				else
				{
					// pick a completely random monster (barring some exceptions)
					const std::set<Monster> typesToSkip
					{
	                    LICH, SHOPKEEPER, DEVIL, MIMIC, CRAB, BAT_SMALL,
	                    MINOTAUR, LICH_FIRE, LICH_ICE, NOTHING,
	                    SENTRYBOT, SPELLBOT, GYROBOT, DUMMYBOT,
						REVENANT_SKULL,
						MINIMIMIC,
						MONSTER_ADORCISED_WEAPON,
						FLAME_ELEMENTAL,
						HOLOGRAM,
						EARTH_ELEMENTAL,
						DUCK_SMALL,
						WATER_ELEMENTAL,
						GRYPHON,
						HAUNTED_ARMOR,
						DRAGON,
						MONSTER_UNUSED_11,
						MONSTER_UNUSED_12,
						MONSTER_UNUSED_13,
						MONSTER_UNUSED_14,
						MONSTER_UNUSED_15,
						MOTH_SMALL
	                };
	                
					std::vector<Monster> possibleTypes;
					for ( int i = 0; i < NUMMONSTERS; ++i )
					{
						const Monster mon = static_cast<Monster>(i);
						if ( typesToSkip.find(mon) == typesToSkip.end() )
						{
							possibleTypes.push_back(mon);
						}
					}
	                SUMMONTRAP_MONSTER = possibleTypes.at(rng.rand() % possibleTypes.size());
				}

				int count = 0;
				for ( count = 0; count < SUMMONTRAP_COUNT; count++ )
				{
					Entity* monster = nullptr;
					int typeToSpawn = SUMMONTRAP_MONSTER;
					if ( useCustomMonsters && customMonsterType != NOTHING )
					{
						typeToSpawn = customMonsterType;
					}

					auto summonNPCStats = summon_trap_storage.pickStat(my->getUID(), rng);
					if ( summonNPCStats )
					{
						typeToSpawn = summonNPCStats->type;
						useCustomMonsters = false;
					}

					bool forceLocation = false;
					if ( !strcmp(map.filename, "arena.lmp") )
					{
						forceLocation = true;
					}
					if ( typeToSpawn == GRYPHON )
					{
						forceLocation = true;
					}

					monster = summonMonster(static_cast<Monster>(typeToSpawn), my->x, my->y, forceLocation);
					Stat* monsterStats = monster->getStats();
					if ( monster && monsterStats )
					{
						monster->seedEntityRNG(rng.getU32());
						if ( !(gameModeManager.getMode() == gameModeManager.GAME_MODE_TUTORIAL
							|| gameModeManager.getMode() == gameModeManager.GAME_MODE_TUTORIAL_INIT) )
						{
							if ( !foundTriggerEntity )
							{
								for ( int c = 0; c < MAXPLAYERS; ++c )
								{
									Compendium_t::Events_t::eventUpdateWorld(c, Compendium_t::CPDM_TRAP_SUMMONED_MONSTERS, "summoning trap", 1);
								}
							}
						}
						if ( useCustomMonsters )
						{
							std::string variantName = "default";
							if ( fixedCustomMonster )
							{
								variantName = monsterCurveCustomManager.rollFixedMonsterVariant(map.name, typeToSpawn);
							}
							else
							{
								variantName = monsterCurveCustomManager.rollMonsterVariant(map.name, typeToSpawn);
							}
							if ( variantName.compare("default") != 0 )
							{
								Monster tmp = NOTHING;
								monsterCurveCustomManager.createMonsterFromFile(monster, monsterStats, variantName, tmp);
							}
						}
						else
						{
							monsterStats->MISC_FLAGS[STAT_FLAG_DISABLE_MINIBOSS] = 1; // disable champion normally.
						}
						monsterStats->setAttribute("spawn_no_sleep", "1");
						if ( typeToSpawn == GRYPHON )
						{
							monsterStats->setAttributeInt("gryphon_summoned", 1);
						}

						if ( summonNPCStats )
						{
							for ( int c = 0; c < ITEM_SLOT_NUM; c++ )
							{
								monsterStats->EDITOR_ITEMS[c] = 0;
							}
							strcpy(monsterStats->name, summonNPCStats->name);
							monsterStats->copyNPCStatsAndInventoryFrom(*summonNPCStats);
						}

						if ( my->summonTrapSetHostility == Stat::MONSTER_FORCE_PLAYER_ALLY
							|| my->summonTrapSetHostility == Stat::MONSTER_FORCE_PLAYER_ENEMY
							|| my->summonTrapSetHostility == Stat::MONSTER_FORCE_PLAYER_RECRUITABLE )
						{
							monsterStats->monsterForceAllegiance = my->summonTrapSetHostility;
							serverUpdateEntityStatFlag(monster, 20);
						}

						if ( foundTriggerEntity )
						{
							monster->lookAtEntity(*foundTriggerEntity);
							if ( monster->checkEnemy(foundTriggerEntity) )
							{
								monster->monsterAcquireAttackTarget(*foundTriggerEntity, MONSTER_STATE_PATH);
							}
							if ( foundTriggerEntity->behavior == &actPlayer )
							{
								messagePlayer(foundTriggerEntity->skill[2], MESSAGE_INTERACTION, Language::get(6248),
									getMonsterLocalizedName(monsterStats->type).c_str());
							}
						}
						else
						{
							if ( my->summonTrapFindTargetRange != 0 )
							{
								int x1 = my->summonTrapFindTargetRange & 0xFF;
								int x2 = (my->summonTrapFindTargetRange >> 8) & 0xFF;
								int y1 = (my->summonTrapFindTargetRange >> 16) & 0xFF;
								int y2 = (my->summonTrapFindTargetRange >> 24) & 0xFF;

								real_t dist = 10000.f;
								real_t sightrange = 256.0;
								Entity* toAttack = nullptr;
								for ( node_t* node = map.creatures->first; node; node = node->next )
								{
									Entity* target = (Entity*)node->element;
									int findx = static_cast<int>(target->x) >> 4;
									int findy = static_cast<int>(target->y) >> 4;
									if ( findx >= x1 && findx <= x2 && findy >= y1 && findy <= y2 )
									{
										if ( ((target->behavior == &actMonster && target->monsterAllyGetPlayerLeader()) || target->behavior == &actPlayer) && target != monster
											&& monster->checkEnemy(target) && target->monsterIsTargetable() )
										{
											real_t oldDist = dist;
											dist = sqrt(pow(monster->x - target->x, 2) + pow(monster->y - target->y, 2));
											if ( dist < sightrange && dist <= oldDist )
											{
												double tangent = atan2(target->y - monster->y, target->x - monster->x);
												//lineTrace(entity, entity->x, entity->y, tangent, sightrange, 0, false);
												//if ( hit.entity == target )
												//{
													//my->monsterLookTime = 1;
													//my->monsterMoveTime = local_rng.rand() % 10 + 1;
												monster->monsterLookDir = tangent;
												monster->lookAtEntity(*target);
												toAttack = target;
												//}
											}
											else
											{
												dist = oldDist;
											}
										}
									}
								}
								if ( toAttack )
								{
									monster->monsterAcquireAttackTarget(*toAttack, MONSTER_STATE_PATH);
								}
							}
						}
					}
				}

				int x = my->x / 16;
				int y = my->y / 16;
				int mapIndex = (y)*MAPLAYERS + (x)*MAPLAYERS * map.height;
				bool splash = false;
				if ( x > 0 && x < map.width && y > 0 && y < map.height )
				{
					if ( map.tiles[mapIndex] )
					{
						if ( lavatiles[map.tiles[mapIndex]] || swimmingtiles[map.tiles[mapIndex]] )
						{
							splash = true;
						}
					}
				}
				if ( splash )
				{
					playSoundEntity(my, 136, 128);
				}
				else
				{
					playSoundEntity(my, 153, 128);
				}

				if ( !SUMMONTRAP_INITIALIZED )
				{
					if ( SUMMONTRAP_MONSTER < KOBOLD )
					{
						//messagePlayer(clientnum, Language::get(2352), Language::get(90 + SUMMONTRAP_MONSTER));
					}
					else if ( SUMMONTRAP_MONSTER >= KOBOLD )
					{
						//messagePlayer(clientnum, Language::get(2352), Language::get(2000 + (SUMMONTRAP_MONSTER - 21)));
					}
					SUMMONTRAP_INITIALIZED = 1; // trap is starting up for the first time.
				}

				if ( pickedRandomMonsters )
				{
					SUMMONTRAP_MONSTER = -1;
				}

				if ( (SUMMONTRAP_FAILURERATE != 0) && (rng.rand() % 100 < SUMMONTRAP_FAILURERATE) )
				{
					// trap breaks!
					SUMMONTRAP_FIRED = 1;
					//playSoundEntity(my, 76, 128);
					return;
				}

				if ( SUMMONTRAP_SPAWNCYCLES > 0 )
				{
					--SUMMONTRAP_SPAWNCYCLES; // decrement the amount of spawn chances left.
					if ( SUMMONTRAP_SPAWNCYCLES == 0 )
					{
						// trap is finished running
						SUMMONTRAP_FIRED = 1;
						//playSoundEntity(my, 76, 128);
					}	
				}
				else
				{
					// trap keeps running.
				}
			}
		}
	}
	else
	{
		SUMMONTRAP_TICKS_TO_FIRE = 0;
	}
	return;
}
