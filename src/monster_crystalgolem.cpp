/*-------------------------------------------------------------------------------

	BARONY
	File: monster_crystalgolem.cpp
	Desc: implements all of the crystal golem monster's code

	Copyright 2013-2016 (c) Turning Wheel LLC, all rights reserved.
	See LICENSE for details.

-------------------------------------------------------------------------------*/

#include "main.hpp"
#include "game.hpp"
#include "stat.hpp"
#include "entity.hpp"
#include "items.hpp"
#include "monster.hpp"
#include "engine/audio/sound.hpp"
#include "net.hpp"
#include "collision.hpp"
#include "player.hpp"
#include "magic/magic.hpp"
#include "prng.hpp"
#include "mod_tools.hpp"

void initCrystalgolem(Entity* my, Stat* myStats)
{
	node_t* node;

	my->flags[BURNABLE] = false;
	my->initMonster(475);
	my->z = -1.5;

	if ( multiplayer != CLIENT )
	{
		MONSTER_SPOTSND = 273;
		MONSTER_SPOTVAR = 3;
		MONSTER_IDLESND = 266;
		MONSTER_IDLEVAR = 3;

		if ( myStats->getAttribute("special_npc") == "sherman_pilot"
			|| myStats->getAttribute("special_npc") == "golem_pilot" )
		{
			MONSTER_SPOTSND = 273;
			MONSTER_SPOTVAR = 2;
			MONSTER_IDLESND = 295;
			MONSTER_IDLEVAR = 2;
		}
	}
	if ( multiplayer != CLIENT && !MONSTER_INIT )
	{
		auto& rng = my->entity_rng ? *my->entity_rng : local_rng;

		if ( myStats != nullptr )
		{
			if ( !myStats->leader_uid )
			{
				myStats->leader_uid = 0;
			}

			// apply random stat increases if set in stat_shared.cpp or editor
			setRandomMonsterStats(myStats, rng);

			// generate 6 items max, less if there are any forced items from boss variants
			int customItemsToGenerate = ITEM_CUSTOM_SLOT_LIMIT;

			// boss variants
			bool boss =
				rng.rand() % 50 == 0 &&
				!my->flags[USERFLAG2] &&
				!myStats->MISC_FLAGS[STAT_FLAG_DISABLE_MINIBOSS];
			if ( (boss || (*cvar_summonBosses && conductGameChallenges[CONDUCT_CHEATS_ENABLED])) 
				&& myStats->leader_uid == 0
				&& myStats->getAttribute("special_npc") == "" )
			{
				myStats->setAttribute("special_npc", "golem_pilot");
				strcpy(myStats->name, MonsterData_t::getSpecialNPCName(*myStats).c_str());
			}

			// random effects
			if ( rng.rand() % 8 == 0 && myStats->getAttribute("spawn_no_sleep") == "" )
			{
				myStats->setEffectActive(EFF_ASLEEP, 1);
				myStats->EFFECTS_TIMERS[EFF_ASLEEP] = 1800 + rng.rand() % 3600;
			}

			// generates equipment and weapons if available from editor
			createMonsterEquipment(myStats, rng);

			// create any custom inventory items from editor if available
			createCustomInventory(myStats, customItemsToGenerate, rng);

			// count if any custom inventory items from editor
			int customItems = countCustomItems(myStats); //max limit of 6 custom items per entity.

														 // count any inventory items set to default in edtior
			int defaultItems = countDefaultItems(myStats);

			if ( myStats->getAttribute("special_npc") == "sherman_pilot"
				|| myStats->getAttribute("special_npc") == "golem_pilot" )
			{
				if ( myStats->getAttribute("special_npc") == "golem_pilot" )
				{
					my->sprite = 2717;
				}
				else
				{
					my->sprite = 2682;
				}

				myStats->HP += 100;
				myStats->LVL += 5;
				myStats->INT = 5;

				if ( myStats->getAttribute("special_npc") == "sherman_pilot" )
				{
					int bonuses = 0;
					int flags = myStats->getAttributeInt("sherman_flags");
					for ( int i = 2; i < 8; ++i )
					{
						if ( (Uint32)flags & (1 << i) )
						{
							++bonuses;
						}
					}

					myStats->setAttributeInt("sherman_pwr", 0);
					for ( int i = 0; i < bonuses; ++i )
					{
						if ( i < 2 )
						{
							myStats->DEX += 3;
						}
						myStats->modifyAttributeInt("sherman_pwr", 50);
						myStats->CON += 1;
						myStats->STR += 5;
						myStats->HP += 100;
						myStats->LVL = myStats->STR;
					}
				}
				else
				{
					myStats->DEX += 3;
				}

				myStats->MAXHP = myStats->HP;
				myStats->OLDHP = myStats->HP;
				myStats->PER += 20;

				myStats->clearEffect(EFF_ASLEEP);
				myStats->EFFECTS_TIMERS[EFF_ASLEEP] = 0;

				MONSTER_SPOTSND = 273;
				MONSTER_SPOTVAR = 2;
				MONSTER_IDLESND = 295;
				MONSTER_IDLEVAR = 2;

				switch ( defaultItems )
				{
				case 6:
				case 5:
				case 4:
				case 3:
					newItem(static_cast<ItemType>(TOOL_COMPACT_MAGIC_SCRAP), static_cast<Status>(DECREPIT), 0, 10, rng.rand(), false, &myStats->inventory);
				case 2:
					newItem(static_cast<ItemType>(TOOL_COMPACT_METAL_SCRAP), static_cast<Status>(DECREPIT), 0, 10, rng.rand(), false, &myStats->inventory);
				case 1:
					newItem(static_cast<ItemType>(CRYSTAL_BREASTPIECE + rng.rand() % 5), static_cast<Status>(EXCELLENT), 1, 1, rng.rand(), false, &myStats->inventory);
					break;
				default:
					break;
				}
			}
			else
			{
				// generate the default inventory items for the monster, provided the editor sprite allowed enough default slots
				switch ( defaultItems )
				{
				case 6:
				case 5:
				case 4:
				case 3:
					if ( rng.rand() % 10 == 0 ) // 10% for gemstone, rock to obsidian.
					{
						newItem(static_cast<ItemType>(GEM_ROCK + rng.rand() % 17), static_cast<Status>(WORN + rng.rand() % 3), 0, 1, rng.rand(), false, &myStats->inventory);
					}
				case 2:
					if ( rng.rand() % 20 == 0 ) // 5% for secondary armor/weapon.
					{
						if ( rng.rand() % 2 == 0 ) // 50% armor
						{
							newItem(static_cast<ItemType>(CRYSTAL_BREASTPIECE + rng.rand() % 5), static_cast<Status>(DECREPIT + rng.rand() % 4), -2 + rng.rand() % 5, 1, rng.rand(), false, &myStats->inventory);
						}
						else // 50% weapon
						{
							if ( rng.rand() % 5 == 0 ) // 1 in 5 is shuriken, 1-3 count.
							{
								newItem(static_cast<ItemType>(CRYSTAL_SHURIKEN), EXCELLENT, -2 + rng.rand() % 5, 1 + rng.rand() % 3, rng.rand(), false, &myStats->inventory);
							}
							else // pick 1 of 4 normal weapons.
							{
								newItem(static_cast<ItemType>(CRYSTAL_SWORD + rng.rand() % 4), static_cast<Status>(DECREPIT + rng.rand() % 4), -2 + rng.rand() % 5, 1, rng.rand(), false, &myStats->inventory);
							}
						}
					}
				case 1:
					if ( rng.rand() % 2 == 0 ) // 50% armor
					{
						newItem(static_cast<ItemType>(CRYSTAL_BREASTPIECE + rng.rand() % 5), static_cast<Status>(DECREPIT + rng.rand() % 4), -2 + rng.rand() % 5, 1, rng.rand(), false, &myStats->inventory);
					}
					else // 50% weapon
					{
						if ( rng.rand() % 5 == 0 ) // 1 in 5 is shuriken, 1-3 count.
						{
							newItem(static_cast<ItemType>(CRYSTAL_SHURIKEN), EXCELLENT, -2 + rng.rand() % 5, 1 + rng.rand() % 3, rng.rand(), false, &myStats->inventory);
						}
						else // pick 1 of 4 normal weapons.
						{
							newItem(static_cast<ItemType>(CRYSTAL_SWORD + rng.rand() % 4), static_cast<Status>(DECREPIT + rng.rand() % 4), -2 + rng.rand() % 5, 1, rng.rand(), false, &myStats->inventory);
						}
					}
					break;
				default:
					break;
				}
			}

			my->setHardcoreStats(*myStats);
		}
	}

	bool isPilot = (my->sprite == 2682 || my->sprite == 2717);

	// torso
	Entity* entity = newEntity(isPilot ? 2683 : 476, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[CRYSTALGOLEM][1][0]; // 0
	entity->focaly = limbs[CRYSTALGOLEM][1][1]; // 0
	entity->focalz = limbs[CRYSTALGOLEM][1][2]; // 0
	entity->behavior = &actCrystalgolemLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// right leg
	entity = newEntity(isPilot ? 2687 : 480, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[CRYSTALGOLEM][2][0]; // 1
	entity->focaly = limbs[CRYSTALGOLEM][2][1]; // 0
	entity->focalz = limbs[CRYSTALGOLEM][2][2]; // 2
	entity->behavior = &actCrystalgolemLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// left leg
	entity = newEntity(isPilot ? 2686 : 479, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[CRYSTALGOLEM][3][0]; // 1
	entity->focaly = limbs[CRYSTALGOLEM][3][1]; // 0
	entity->focalz = limbs[CRYSTALGOLEM][3][2]; // 2
	entity->behavior = &actCrystalgolemLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// right arm
	entity = newEntity(isPilot ? 2685 : 478, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[CRYSTALGOLEM][4][0]; // -.25
	entity->focaly = limbs[CRYSTALGOLEM][4][1]; // 0
	entity->focalz = limbs[CRYSTALGOLEM][4][2]; // 3
	entity->behavior = &actCrystalgolemLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// left arm
	entity = newEntity(isPilot ? 2684 : 477, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[CRYSTALGOLEM][5][0]; // -.25
	entity->focaly = limbs[CRYSTALGOLEM][5][1]; // 0
	entity->focalz = limbs[CRYSTALGOLEM][5][2]; // 3
	entity->behavior = &actCrystalgolemLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);
}

void actCrystalgolemLimb(Entity* my)
{
	my->actMonsterLimb();
}

void crystalgolemDie(Entity* my)
{
	bool isPilot = (my->sprite == 2682 || my->sprite == 2717);

	if ( isPilot )
	{
		playSoundEntity(my, 298 + local_rng.rand() % 4, 128);

		my->flags[PASSABLE] = true;
		if ( Entity* monster = summonMonster(KOBOLD, my->x, my->y) )
		{
			if ( Stat* myStats = my->getStats() )
			{
				if ( Stat* monsterStats = monster->getStats() )
				{
					if ( MonsterData_t::nameMatchesSpecialNPCName(*myStats, "sherman_pilot") )
					{
						monsterStats->setAttribute("special_npc", "sherman");
						strcpy(monsterStats->name, MonsterData_t::getSpecialNPCName(*monsterStats).c_str());
						monsterStats->monsterForceAllegiance = Stat::MONSTER_FORCE_PLAYER_RECRUITABLE;
						serverUpdateEntityStatFlag(monster, 20);
					}
					else
					{
						strcpy(monsterStats->name, Language::get(7464));
					}

					if ( my->monsterTarget != 0 )
					{
						if ( Entity* target = uidToEntity(my->monsterTarget) )
						{
							if ( target->getStats() )
							{
								monster->monsterAcquireAttackTarget(*target, MONSTER_STATE_PATH);
							}
						}
					}

					if ( myStats->leader_uid != 0 )
					{
						if ( Entity* leader = uidToEntity(myStats->leader_uid) )
						{
							if ( forceFollower(*leader, *monster) )
							{
								if ( leader->behavior == &actPlayer )
								{
									Compendium_t::Events_t::eventUpdateMonster(leader->skill[2], Compendium_t::CPDM_RECRUITED, monster, 1);
									monster->monsterAllyIndex = leader->skill[2];
									if ( multiplayer == SERVER )
									{
										serverUpdateEntitySkill(monster, 42); // update monsterAllyIndex for clients.
									}

									// change the color of the hit entity.
									Compendium_t::Events_t::eventUpdateMonster(leader->skill[2], Compendium_t::CPDM_RECRUITED, monster, 1);
									monster->flags[USERFLAG2] = true;
									serverUpdateEntityFlag(monster, USERFLAG2);

									if ( monsterChangesColorWhenAlly(monsterStats) )
									{
										int bodypart = 0;
										for ( node_t* node = monster->children.first; node != nullptr; node = node->next )
										{
											if ( bodypart >= LIMB_HUMANOID_TORSO )
											{
												Entity* tmp = (Entity*)node->element;
												if ( tmp )
												{
													tmp->flags[USERFLAG2] = true;
													//serverUpdateEntityFlag(tmp, USERFLAG2);
												}
											}
											++bodypart;
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	my->removeMonsterDeathNodes();

	for ( int c = 0; c < 6; c++ )
	{
		Entity* gib = spawnGib(my);
		if ( gib )
		{
			if ( isPilot )
			{
				if ( c < 5 ) {
					gib->sprite = 2683 + c;
					gib->skill[5] = 1; // poof
					serverSpawnGibForClient(gib);
				}
			}
			else
			{
				if ( c < 6 ) {
					gib->sprite = 475 + c;
					gib->skill[5] = 1; // poof
					serverSpawnGibForClient(gib);
				}
			}
		}
	}

	playSoundEntity(my, 269 + local_rng.rand() % 4, 128);

	list_RemoveNode(my->mynode);
	return;
}

#define CRYSTALGOLEMWALKSPEED .12

void crystalgolemMoveBodyparts(Entity* my, Stat* myStats, double dist)
{
	node_t* node;
	Entity* entity = nullptr;
	Entity* leftbody = nullptr;
	Entity* leftarm = nullptr;
	int bodypart;

	bool debugModel = monsterDebugModels(my, &dist);

	if ( multiplayer != CLIENT )
	{
		if ( myStats->getAttribute("special_npc") == "sherman_pilot"
			|| myStats->getAttribute("special_npc") == "golem_pilot" )
		{
			if ( myStats->getAttribute("special_npc") == "sherman_pilot" )
			{
				if ( !my->monsterAllyGetPlayerLeader() )
				{
					if ( myStats->monsterForceAllegiance != Stat::MONSTER_FORCE_PLAYER_RECRUITABLE )
					{
						myStats->monsterForceAllegiance = Stat::MONSTER_FORCE_PLAYER_RECRUITABLE;
						serverUpdateEntityStatFlag(my, 20);
					}
				}
			}

			if ( myStats->getAttributeInt("pilot_melee") > 0  )
			{
				myStats->modifyAttributeInt("pilot_melee", -1);
				if ( Entity* target = uidToEntity(my->monsterTarget) )
				{
					if ( entityDist(my, target) >= 40.0 )
					{
						myStats->modifyAttributeInt("pilot_melee", -5);
					}
				}
				if ( MONSTER_ATTACK > 0 )
				{
					myStats->setAttributeInt("pilot_melee", std::max(1, myStats->getAttributeInt("pilot_melee")));
				}
				myStats->setAttributeInt("pilot_melee", std::max(0, myStats->getAttributeInt("pilot_melee")));
			}
		}

		if ( my->ticks == 50 )
		{
			if ( !strcmp(map.filename, "automat.lmp")
				&& myStats->getAttribute("special_npc") == "sherman_pilot" )
			{
				int roll = local_rng.rand() % 3;
				for ( int c = 0; c < MAXPLAYERS; ++c )
				{
					if ( !client_disconnected[c] )
					{
						players[c]->worldUI.worldTooltipDialogue.createDialogueTooltip(my->getUID(),
							Player::WorldUI_t::WorldTooltipDialogue_t::DIALOGUE_BROADCAST, Language::get(7552 + roll));
					}
				}
			}
		}
	}

	// set invisibility //TODO: isInvisible()?
	if ( multiplayer != CLIENT )
	{
		if ( myStats->getEffectActive(EFF_INVISIBLE) )
		{
			my->flags[INVISIBLE] = true;
			my->flags[BLOCKSIGHT] = false;
			bodypart = 0;
			for (node = my->children.first; node != nullptr; node = node->next)
			{
				if ( bodypart < 2 )
				{
					bodypart++;
					continue;
				}
				if ( bodypart >= 7 )
				{
					break;
				}
				entity = (Entity*)node->element;
				if ( !entity->flags[INVISIBLE] )
				{
					entity->flags[INVISIBLE] = true;
					serverUpdateEntityBodypart(my, bodypart);
				}
				bodypart++;
			}
		}
		else
		{
			my->flags[INVISIBLE] = false;
			my->flags[BLOCKSIGHT] = true;
			bodypart = 0;
			for (node = my->children.first; node != nullptr; node = node->next)
			{
				if ( bodypart < 2 )
				{
					bodypart++;
					continue;
				}
				if ( bodypart >= 7 )
				{
					break;
				}
				entity = (Entity*)node->element;
				if ( entity->flags[INVISIBLE] )
				{
					entity->flags[INVISIBLE] = false;
					serverUpdateEntityBodypart(my, bodypart);
					serverUpdateEntityFlag(my, INVISIBLE);
				}
				bodypart++;
			}
		}

		// sleeping
		if ( myStats->getEffectActive(EFF_ASLEEP) )
		{
			my->z = 1.5;
		}
		else
		{
			my->z = -1.5;
		}
		my->creatureHandleLiftZ();
	}

	bool isPilot = (my->sprite == 2682 || my->sprite == 2717);

	//Move bodyparts
	for (bodypart = 0, node = my->children.first; node != nullptr; node = node->next, bodypart++)
	{
		if ( bodypart < 2 )
		{
			// post-swing head animation. client doesn't need to adjust the entity pitch, server will handle.
			if ( bodypart == 1 && multiplayer != CLIENT )
			{
				if ( my->monsterAnimationLimbOvershoot >= ANIMATE_OVERSHOOT_TO_SETPOINT )
				{
					if ( isPilot )
					{
						if ( limbAnimateToLimit(my, ANIMATE_PITCH, 0.1, 0.0, false, 0.0) )
						{
							my->monsterAnimationLimbOvershoot = 0;
						}
					}
					else
					{
						limbAnimateWithOvershoot(my, ANIMATE_PITCH, 0.2, PI / 4, 0.1, 0, ANIMATE_DIR_POSITIVE);
					}
				}
			}
			continue;
		}
		entity = (Entity*)node->element;
		entity->x = my->x;
		entity->y = my->y;
		entity->z = my->z;
		entity->yaw = my->yaw;
		if ( bodypart == 3 || bodypart == 6 )
		{
			// right leg, left arm.
			if ( bodypart == 3 )
			{
				// set leftbody to the left leg.
				leftbody = (Entity*)node->next->element;
			}
			if ( bodypart == 3 || MONSTER_ATTACK == 0 
				|| (MONSTER_ATTACK == MONSTER_POSE_SPECIAL_WINDUP1
					|| MONSTER_ATTACK == MONSTER_POSE_MAGIC_WINDUP1) )
			{
				// swing right leg, left arm in sync.
				if ( dist > 0.1 )
				{
					if ( !leftbody->skill[0] )
					{
						entity->pitch -= dist * CRYSTALGOLEMWALKSPEED;
						if ( entity->pitch < -PI / 4.0 )
						{
							entity->pitch = -PI / 4.0;
							if ( bodypart == 3 && entity->skill[0] == 0 )
							{
								playSoundEntityLocal(my, 115, 128);
								entity->skill[0] = 1;
								/*if ( local_rng.rand() % 4 == 0 )
								{
									playSoundEntityLocal(my, 266, 32);
								}*/
							}
						}
					}
					else
					{
						entity->pitch += dist * CRYSTALGOLEMWALKSPEED;
						if ( entity->pitch > PI / 4.0 )
						{
							entity->pitch = PI / 4.0;
							if ( bodypart == 3 && entity->skill[0] == 1 )
							{
								playSoundEntityLocal(my, 115, 128);
								entity->skill[0] = 0;
							}
						}
					}
				}
				else
				{
					// if not moving, reset position of the leg/arm.
					if ( entity->pitch < 0 )
					{
						entity->pitch += 1 / fmax(dist * .1, 10.0);
						if ( entity->pitch > 0 )
						{
							entity->pitch = 0;
						}
					}
					else if ( entity->pitch > 0 )
					{
						entity->pitch -= 1 / fmax(dist * .1, 10.0);
						if ( entity->pitch < 0 )
						{
							entity->pitch = 0;
						}
					}
				}
			}
			else
			{
				// ATTACK!
				// move left arm

				// vertical chop windup
				if ( MONSTER_ATTACK == MONSTER_POSE_MELEE_WINDUP1 )
				{
					if ( MONSTER_ATTACKTIME == 0 )
					{
						// init rotations
						entity->pitch = 0;
						entity->roll = 0;
					}

					limbAnimateToLimit(entity, ANIMATE_PITCH, -0.25, 5 * PI / 4, false, 0);
					entity->skill[0] = 0;

					if ( MONSTER_ATTACKTIME >= ANIMATE_DURATION_WINDUP )
					{
						if ( multiplayer != CLIENT )
						{
							my->attack(1, 0, nullptr);
						}
					}
				}
				// vertical chop attack
				else if ( MONSTER_ATTACK == 1 )
				{
					if ( entity->skill[0] == 0 )
					{
						if ( limbAnimateToLimit(entity, ANIMATE_PITCH, 0.3, PI / 3, false, 0) )
						{
							entity->skill[0] = 1;
						}
					}
					else if ( entity->skill[0] == 1 )
					{
						if ( limbAnimateToLimit(entity, ANIMATE_PITCH, -0.2, PI / 4, false, 0) )
						{
							entity->skill[0] = leftbody->skill[0];
							entity->pitch = leftbody->pitch;
							MONSTER_ATTACK = 0;
						}
					}
				}
				// horizontal chop windup
				else if ( MONSTER_ATTACK == MONSTER_POSE_MELEE_WINDUP2 )
				{
					if ( MONSTER_ATTACKTIME == 0 )
					{
						// init rotations
						entity->pitch = 0;
						entity->roll = 0;
					}
					limbAnimateToLimit(entity, ANIMATE_PITCH, -0.25, PI, false, 0);
					limbAnimateToLimit(entity, ANIMATE_ROLL, -0.25, 7 * PI / 4, false, 0);
					entity->monsterAnimationLimbOvershoot = ANIMATE_OVERSHOOT_TO_SETPOINT;

					if ( MONSTER_ATTACKTIME >= ANIMATE_DURATION_WINDUP )
					{
						if ( multiplayer != CLIENT )
						{
							//serverUpdateEntitySkill(entity, 30); // update overshoot flag
							my->attack(2, 0, nullptr);
						}
					}
				}
				// horizontal chop attack
				else if ( MONSTER_ATTACK == 2 )
				{
					limbAnimateToLimit(entity, ANIMATE_PITCH, 0.3, 0, false, 0.0);
					if ( limbAnimateWithOvershoot(entity, ANIMATE_ROLL, 0.25, PI / 2, 0.1, 0, ANIMATE_DIR_POSITIVE) == ANIMATE_OVERSHOOT_TO_ENDPOINT )
					{
						entity->skill[0] = leftbody->skill[0];
						entity->pitch = leftbody->pitch;
						entity->roll = 0;
						MONSTER_ATTACK = 0;
					}
				}

				// special double vertical chop
				else if ( MONSTER_ATTACK == MONSTER_POSE_MELEE_WINDUP3 )
				{
					if ( MONSTER_ATTACKTIME == 0 )
					{
						// init rotations
						entity->pitch = 0;
						entity->roll = 0;
						//createParticleDot(my);
						createParticleFociLight(my, SPELL_NONE, false);
						if ( multiplayer != CLIENT )
						{
							myStats->setEffectActive(EFF_PARALYZED, 1);
							myStats->EFFECTS_TIMERS[EFF_PARALYZED] = 60;
						}
					}
					
					if ( MONSTER_ATTACKTIME < 40 )
					{
						// move the head.
						limbAnimateToLimit(my, ANIMATE_PITCH, -0.1, 11 * PI / 6, true, 0.1);

						// raise left arm and tilt.
						limbAnimateToLimit(entity, ANIMATE_PITCH, -0.1, 9 * PI / 8, true, 0.1);
						limbAnimateToLimit(entity, ANIMATE_ROLL, -0.2, PI / 16, false, 0);
					}
					else if ( MONSTER_ATTACKTIME == 40 )
					{
						playSoundEntityLocal(my, MONSTER_SPOTSND, 128);
					}
					else if ( MONSTER_ATTACKTIME > 50 )
					{
						if ( multiplayer != CLIENT )
						{
						// set overshoot for head animation
							my->monsterAnimationLimbOvershoot = ANIMATE_OVERSHOOT_TO_SETPOINT;
							my->attack(MONSTER_POSE_GOLEM_SMASH, MAXCHARGE, nullptr);
						}
					}
				}
				
				// golem smash after windup3
				else if ( MONSTER_ATTACK == MONSTER_POSE_GOLEM_SMASH )
				{
					if ( limbAnimateToLimit(entity, ANIMATE_PITCH, 0.25, PI / 4, false, 0) )
					{
						entity->skill[0] = leftbody->skill[0];
						entity->pitch = leftbody->pitch;
						entity->roll = 0;
						if ( multiplayer != CLIENT )
						{
							if ( myStats->getEffectActive(EFF_PARALYZED) )
							{
								myStats->clearEffect(EFF_PARALYZED);
								myStats->EFFECTS_TIMERS[EFF_PARALYZED] = 0;
							}
						}
						MONSTER_ATTACK = 0;
					}
					MONSTER_ATTACKTIME++; // manually increment counter
				}

				/*else if ( MONSTER_ATTACK == MONSTER_POSE_SPECIAL_WINDUP1
					|| MONSTER_ATTACK == MONSTER_POSE_MAGIC_WINDUP1 )
				{
					if ( entity->pitch < 0 || entity->pitch >= PI )
					{
						limbAnimateToLimit(entity, ANIMATE_PITCH, 0.2, 0.0, false, 0);
					}
					else
					{
						limbAnimateToLimit(entity, ANIMATE_PITCH, -0.2, 0.0, false, 0);
					}
				}*/
			}
		}
		else if ( bodypart == 4 || bodypart == 5 )
		{
			// right arm
			if ( bodypart == 5 )
			{
				if ( MONSTER_ATTACK > 0 )
				{
					// get leftarm from bodypart 6 element if ready to attack
					leftarm = (Entity*)node->next->element;

					if ( MONSTER_ATTACK == MONSTER_POSE_GOLEM_SMASH || MONSTER_ATTACK == MONSTER_POSE_MELEE_WINDUP3
						|| MONSTER_ATTACK == 1 || MONSTER_ATTACK == MONSTER_POSE_MELEE_WINDUP1 )
					{
						if ( leftarm != nullptr )
						{
							// follow the right arm animation.
							entity->pitch = leftarm->pitch;
							entity->roll = -leftarm->roll;
						}
					}
					else if ( MONSTER_ATTACK == MONSTER_POSE_MELEE_WINDUP2 )
					{
						limbAnimateToLimit(entity, ANIMATE_PITCH, -0.2, PI / 3, false, 0);
						entity->skill[0] = 0;
					}
					else if ( MONSTER_ATTACK == 2 )
					{
						if ( entity->skill[0] == 0 )
						{
							if ( limbAnimateToLimit(entity, ANIMATE_PITCH, 0.25, PI / 4, false, 0) )
							{
								entity->skill[0] = 1;
							}
						}
						else if ( entity->skill[0] == 1 )
						{
							limbAnimateToLimit(entity, ANIMATE_PITCH, -0.25, 0, false, 0);
						}
					}
					else if ( MONSTER_ATTACK == MONSTER_POSE_MAGIC_WINDUP1 )
					{
						if ( MONSTER_ATTACKTIME == 0 )
						{
							// init rotations
							entity->pitch = 0;
							entity->roll = 0;
							entity->skill[0] = 0;
						}

						if ( entity->skill[0] == 0 )
						{
							if ( limbAnimateToLimit(entity, ANIMATE_PITCH, 0.05, PI / 4, false, 0.0) )
							{
								entity->skill[0] = 1;
							}
						}
						else if ( entity->skill[0] == 1 )
						{
							if ( limbAnimateToLimit(entity, ANIMATE_PITCH, -0.2, 14 * PI / 8, false, 0.0) )
							{
								entity->skill[0] = 2;
							}
						}
						else if ( entity->skill[0] == 2 )
						{
							if ( limbAnimateToLimit(entity, ANIMATE_PITCH, 0.05, 0.0, false, 0.0) )
							{
								entity->skill[0] = 3;
							}
						}

						if ( MONSTER_ATTACKTIME == 20 )
						{
							if ( multiplayer != CLIENT )
							{
								CastSpellProps_t props;
								if ( local_rng.rand() % 4 == 0 )
								{
									props.powerBonusPercent = 100 + myStats->getAttributeInt("sherman_pwr") * 2;
									castSpell(my->getUID(), getSpellFromID(SPELL_BLEED), true, false, false, &props);
								}
								else
								{
									props.powerBonusPercent = 50 + myStats->getAttributeInt("sherman_pwr");
									castSpell(my->getUID(), getSpellFromID(SPELL_MAGICMISSILE), true, false, false, &props);
								}
							}
						}

						if ( MONSTER_ATTACKTIME >= 45 )
						{
							MONSTER_ATTACK = 0;
							entity->skill[0] = leftbody->skill[0];
							entity->pitch = leftbody->pitch;
							entity->roll = 0;
						}
					}
					else if ( MONSTER_ATTACK == MONSTER_POSE_SPECIAL_WINDUP1 )
					{
						if ( MONSTER_ATTACKTIME == 0 )
						{
							// init rotations
							entity->pitch = 0;
							entity->roll = 0;
							entity->skill[0] = 0;
							playSoundEntityLocal(my, 170, 64);
							playSoundEntityLocal(my, 887, 128);
						}

						if ( MONSTER_ATTACKTIME <= 50 )
						{
							if ( multiplayer != CLIENT )
							{
								limbAnimateToLimit(my, ANIMATE_PITCH, -0.1, 11 * PI / 6, false, 0.1);
							}
							limbAnimateToLimit(entity, ANIMATE_PITCH, -0.1, 11 * PI / 8, true, 0.1);
							limbAnimateToLimit(entity, ANIMATE_ROLL, -0.05, 15 * PI / 8, false, 0.0);
							//entity->roll = -(PI / 8) * std::min(1.0, MONSTER_ATTACKTIME / 50.0);

							if ( MONSTER_ATTACKTIME == 50 )
							{
								if ( multiplayer != CLIENT )
								{
									my->monsterAnimationLimbOvershoot = ANIMATE_OVERSHOOT_TO_SETPOINT;
								}
							}
						}
						else
						{
							if ( entity->skill[0] == 0 )
							{
								if ( limbAnimateToLimit(entity, ANIMATE_PITCH, 0.2, PI / 4, false, 0.0) )
								{
									entity->skill[0] = 1;
								}
							}
							else if ( entity->skill[0] == 1 )
							{
								if ( limbAnimateToLimit(entity, ANIMATE_PITCH, -0.2, 0.0, false, 0.0) )
								{
									entity->skill[0] = 2;
								}
							}
							limbAnimateToLimit(entity, ANIMATE_ROLL, 0.1, 0.0, false, 0.0);

							if ( MONSTER_ATTACKTIME == 70 )
							{
								if ( multiplayer != CLIENT && (MONSTER_ATTACKTIME - 70) % 10 == 0 )
								{
									CastSpellProps_t props;
									if ( local_rng.rand() % 3 == 0 )
									{
										props.powerBonusPercent = 100 + myStats->getAttributeInt("sherman_pwr");
										castSpell(my->getUID(), getSpellFromID(SPELL_FORCE_BOMBARDMENT), true, false, false, &props);
									}
									else
									{
										props.powerBonusPercent = 200 + myStats->getAttributeInt("sherman_pwr") * 2;
										castSpell(my->getUID(), getSpellFromID(SPELL_FORCE_VOLLEY), true, false, false, &props);
									}
								}
							}

							if ( MONSTER_ATTACKTIME >= 100 )
							{
								MONSTER_ATTACK = 0;
								entity->skill[0] = leftbody->skill[0];
								entity->pitch = leftbody->pitch;
								entity->roll = 0;
							}
						}
					}
				}
				else
				{
					entity->skill[0] = leftbody->skill[0];
					entity->pitch = leftbody->pitch;
					entity->roll = 0;
				}
			}

			if ( bodypart != 5 || (MONSTER_ATTACK == 0) )
			{
				// swing right arm/ left leg in sync
				if ( dist > 0.1 )
				{
					if ( entity->skill[0] )
					{
						entity->pitch -= dist * CRYSTALGOLEMWALKSPEED;
						if ( entity->pitch < -PI / 4.0 )
						{
							entity->skill[0] = 0;
							entity->pitch = -PI / 4.0;
						}
					}
					else
					{
						entity->pitch += dist * CRYSTALGOLEMWALKSPEED;
						if ( entity->pitch > PI / 4.0 )
						{
							entity->skill[0] = 1;
							entity->pitch = PI / 4.0;
						}
					}
				}
				else
				{
					// if not moving, reset position of the leg/arm.
					if ( entity->pitch < 0 )
					{
						entity->pitch += 1 / fmax(dist * .1, 10.0);
						if ( entity->pitch > 0 )
						{
							entity->pitch = 0;
						}
					}
					else if ( entity->pitch > 0 )
					{
						entity->pitch -= 1 / fmax(dist * .1, 10.0);
						if ( entity->pitch < 0 )
						{
							entity->pitch = 0;
						}
					}
				}
			}
		}
		switch ( bodypart )
		{
			// torso
			case 2:
				entity->sprite = isPilot ? 2683 : 476;
				entity->x -= .5 * cos(my->yaw);
				entity->y -= .5 * sin(my->yaw);
				entity->z += 2.25;
				break;
			// right leg
			case 3:
				entity->sprite = isPilot ? 2687 : 480;
				entity->x += 2 * cos(my->yaw + PI / 2) - 1.25 * cos(my->yaw);
				entity->y += 2 * sin(my->yaw + PI / 2) - 1.25 * sin(my->yaw);
				entity->z += 5;
				if ( my->z >= 1.4 && my->z <= 1.6 )
				{
					entity->yaw += PI / 8;
					entity->pitch = -PI / 2;
				}
				else if ( entity->pitch <= -PI / 3 )
				{
					entity->pitch = 0;
				}
				break;
			// left leg
			case 4:
				entity->sprite = isPilot ? 2686 : 479;
				entity->x -= 2 * cos(my->yaw + PI / 2) + 1.25 * cos(my->yaw);
				entity->y -= 2 * sin(my->yaw + PI / 2) + 1.25 * sin(my->yaw);
				entity->z += 5;
				if ( my->z >= 1.4 && my->z <= 1.6 )
				{
					entity->yaw -= PI / 8;
					entity->pitch = -PI / 2;
				}
				else if ( entity->pitch <= -PI / 3 )
				{
					entity->pitch = 0;
				}
				break;
			// right arm
			case 5:
				entity->sprite = isPilot ? 2685 : 478;
				entity->x += 3.5 * cos(my->yaw + PI / 2) - 1 * cos(my->yaw);
				entity->y += 3.5 * sin(my->yaw + PI / 2) - 1 * sin(my->yaw);
				entity->z += .1;
				entity->yaw += MONSTER_WEAPONYAW;
				if ( my->z >= 1.4 && my->z <= 1.6 )
				{
					entity->pitch = 0;
				}

				if ( entity->sprite == 2685 )
				{
					entity->x += limbs[CRYSTALGOLEM][7][0] * cos(my->yaw + PI / 2) + limbs[CRYSTALGOLEM][7][1] * cos(my->yaw);
					entity->y += limbs[CRYSTALGOLEM][7][0] * sin(my->yaw + PI / 2) + limbs[CRYSTALGOLEM][7][1] * sin(my->yaw);
					entity->z += limbs[CRYSTALGOLEM][7][2];

					entity->focalx = limbs[CRYSTALGOLEM][6][0]; // -.25
					entity->focaly = limbs[CRYSTALGOLEM][6][1]; // 0
					entity->focalz = limbs[CRYSTALGOLEM][6][2]; // 3

					if ( ticks % 5 == 0 && MONSTER_ATTACKTIME < 50
						&& (MONSTER_ATTACK == MONSTER_POSE_SPECIAL_WINDUP1 || MONSTER_ATTACK == MONSTER_POSE_MAGIC_WINDUP1) )
					{
						Entity* gib = spawnGib(entity, 16);
						gib->flags[INVISIBLE] = false;
						gib->flags[SPRITE] = true;
						gib->flags[NOUPDATE] = true;
						gib->flags[UPDATENEEDED] = false;
						gib->lightBonus = vec4(0.2f, 0.2f, 0.2f, 0.f);
						//gib->x += 3.5 * cos(entity->yaw);
						//gib->y += 3.5 * sin(entity->yaw);
						gib->z = entity->z;
						gib->scalex = 0.25f; //MAKE 'EM SMALL PLEASE!
						gib->scaley = 0.25f;
						gib->scalez = 0.25f;
						gib->sprite = 16; //TODO: Originally. 22. 16 -- spark sprite instead?
						gib->yaw = ((local_rng.rand() % 6) * 60) * PI / 180.0;
						gib->pitch = (local_rng.rand() % 360) * PI / 180.0;
						gib->roll = (local_rng.rand() % 360) * PI / 180.0;
						gib->vel_x = cos(entity->yaw) * .1;
						gib->vel_y = sin(entity->yaw) * .1;
						gib->vel_z = -.15;
						gib->fskill[3] = 0.01;
						gib->fskill[4] = 0.01; // GIB_SHRINK
						gib->skill[4] = 25; // GIB_LIFESPAN

						real_t focalx = entity->focalx + 3.5;
						real_t focaly = entity->focaly;
						real_t focalz = entity->focalz + 1.5;

						// magic code to translate focals into pure coords (doesn't include focaly)
						real_t xoffset = focalz * sin(entity->pitch + PI) * cos(entity->roll) * cos(entity->yaw);
						real_t yoffset = focalz * sin(entity->pitch + PI) * cos(entity->roll) * sin(entity->yaw);
						xoffset += focalz * sin(entity->roll + PI) * cos(entity->yaw + PI / 2);
						yoffset += focalz * sin(entity->roll + PI) * sin(entity->yaw + PI / 2);

						xoffset += focalx * cos(entity->yaw) * sin(entity->pitch + PI / 2) + focaly * cos(entity->yaw + PI / 2);
						yoffset += focalx * sin(entity->yaw) * sin(entity->pitch + PI / 2) + focaly * sin(entity->yaw + PI / 2);

						real_t zoffset = focalz * cos(entity->pitch) * cos(entity->roll);
						zoffset += focalx * sin(entity->pitch);
						gib->x += xoffset;
						gib->y += yoffset;
						gib->z += zoffset;

						if ( MONSTER_ATTACKTIME < 25 && ticks % 10 == 0 && MONSTER_ATTACK == MONSTER_POSE_SPECIAL_WINDUP1 )
						{
							Uint32 color = makeColor(255, 77, 231, 255);
							for ( int i = 0; i < 4; ++i )
							{
								if ( Entity* fx = createParticleAOEIndicator(entity,
									gib->x, gib->y, gib->z, TICKS_PER_SECOND, 24.0) )
								{
									//fx->yaw = my->yaw + PI / 2;
									if ( i == 0 )
									{
									}
									if ( i >= 2 )
									{
										fx->pitch -= PI / 8;
									}
									else
									{
										fx->pitch += PI / 8;
									}
									if ( i % 2 == 1 )
									{
										fx->pitch += PI;
									}
									fx->z -= 7.5;
									fx->actSpriteFollowUID = 0;
									fx->actSpriteCheckParentExists = 0;
									fx->scalex = 0.25;
									fx->scaley = 0.25;
									fx->fskill[0] = 0.125; // rotate
									if ( auto indicator = AOEIndicators_t::getIndicator(fx->skill[10]) )
									{
										//indicator->arc = PI / 2;
										indicator->indicatorColor = color;
										indicator->loop = false;
										indicator->framesPerTick = 1;
										indicator->ticksPerUpdate = 1;
										indicator->delayTicks = 0;
										indicator->expireAlphaRate = 0.9;
										indicator->cacheType = AOEIndicators_t::CACHE_SUBJUGATE;
									}
								}
							}
						}
					}
				}
				else
				{
					entity->focalx = limbs[CRYSTALGOLEM][4][0]; // -.25
					entity->focaly = limbs[CRYSTALGOLEM][4][1]; // 0
					entity->focalz = limbs[CRYSTALGOLEM][4][2]; // 3
				}
				break;
			// left arm
			case 6:
				entity->sprite = isPilot ? 2684 : 477;
				entity->x -= 3.5 * cos(my->yaw + PI / 2) + 1 * cos(my->yaw);
				entity->y -= 3.5 * sin(my->yaw + PI / 2) + 1 * sin(my->yaw);
				entity->z += .1;
				if ( my->z >= 1.4 && my->z <= 1.6 )
				{
					entity->pitch = 0;
				}

				if ( entity->sprite == 2684 )
				{
					entity->x += limbs[CRYSTALGOLEM][9][0] * cos(my->yaw + PI / 2) + limbs[CRYSTALGOLEM][9][1] * cos(my->yaw);
					entity->y += limbs[CRYSTALGOLEM][9][0] * sin(my->yaw + PI / 2) + limbs[CRYSTALGOLEM][9][1] * sin(my->yaw);
					entity->z += limbs[CRYSTALGOLEM][9][2];

					entity->focalx = limbs[CRYSTALGOLEM][8][0]; // -.25
					entity->focaly = limbs[CRYSTALGOLEM][8][1]; // 0
					entity->focalz = limbs[CRYSTALGOLEM][8][2]; // 3
				}
				else
				{
					entity->focalx = limbs[CRYSTALGOLEM][5][0]; // -.25
					entity->focaly = limbs[CRYSTALGOLEM][5][1]; // 0
					entity->focalz = limbs[CRYSTALGOLEM][5][2]; // 3
				}
				break;
		}
	}
	if ( MONSTER_ATTACK > 0 && MONSTER_ATTACK <= MONSTER_POSE_MAGIC_CAST3 )
	{
		MONSTER_ATTACKTIME++;
	}
	else if ( MONSTER_ATTACK == 0 )
	{
		MONSTER_ATTACKTIME = 0;
	}
	else
	{
		// do nothing, don't reset attacktime or increment it.
	}

}
