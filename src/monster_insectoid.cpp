/*-------------------------------------------------------------------------------

	BARONY
	File: monster_insectoid.cpp
	Desc: implements all of the insectoid monster's code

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

#define INSECTOID_WING_LEFT 12
#define INSECTOID_WING_RIGHT 13
#define INSECTOID_KERRI_HEAD 2692
#define INSECTOID_XAZ_HEAD 2702
int getInsectoidBodySprite(Entity* my, int bodypart)
{
	if ( !my ) { return -1; }

	if ( bodypart == LIMB_HUMANOID_TORSO )
	{
		if ( my->sprite == INSECTOID_KERRI_HEAD )
		{
			return 2695;
		}
		else if ( my->sprite == INSECTOID_XAZ_HEAD )
		{
			return 2705;
		}

		return my->sprite == 1057 ? 1060 : 458;
	}
	else if ( bodypart == LIMB_HUMANOID_LEFTARM )
	{
		if ( my->sprite == INSECTOID_KERRI_HEAD )
		{
			return 2688;
		}
		else if ( my->sprite == INSECTOID_XAZ_HEAD )
		{
			return 2698;
		}

		return my->sprite == 1057 ? 1053 : 451;
	}
	else if ( bodypart == LIMB_HUMANOID_RIGHTARM )
	{
		if ( my->sprite == INSECTOID_KERRI_HEAD )
		{
			return 2689;
		}
		else if ( my->sprite == INSECTOID_XAZ_HEAD )
		{
			return 2699;
		}

		return my->sprite == 1057 ? 1055 : 453;
	}
	else if ( bodypart == LIMB_HUMANOID_LEFTLEG )
	{
		if ( my->sprite == INSECTOID_KERRI_HEAD )
		{
			return 2693;
		}
		else if ( my->sprite == INSECTOID_XAZ_HEAD )
		{
			return 2703;
		}

		return my->sprite == 1057 ? 1058 : 456;
	}
	else if ( bodypart == LIMB_HUMANOID_RIGHTLEG )
	{
		if ( my->sprite == INSECTOID_KERRI_HEAD )
		{
			return 2694;
		}
		else if ( my->sprite == INSECTOID_XAZ_HEAD )
		{
			return 2704;
		}

		return my->sprite == 1057 ? 1059 : 457;
	}
	else if ( bodypart == INSECTOID_WING_LEFT )
	{
		if ( my->sprite == INSECTOID_KERRI_HEAD )
		{
			return 2696;
		}
		else if ( my->sprite == INSECTOID_XAZ_HEAD )
		{
			return 2706;
		}

		return my->sprite == 1057 ? 1061 : 750;
	}
	else if ( bodypart == INSECTOID_WING_RIGHT )
	{
		if ( my->sprite == INSECTOID_KERRI_HEAD )
		{
			return 2697;
		}
		else if ( my->sprite == INSECTOID_XAZ_HEAD )
		{
			return 2707;
		}

		return my->sprite == 1057 ? 1062 : 751;
	}
}

void initInsectoid(Entity* my, Stat* myStats)
{
	node_t* node;

	my->flags[BURNABLE] = true;
	my->initMonster(455); //Sprite 455 = Insectoid head model
	my->z = 0;

	if ( multiplayer != CLIENT )
	{
		if ( myStats->getAttribute("special_npc") == "xaz" )
		{
			my->sprite = INSECTOID_XAZ_HEAD;
		}
		else if ( myStats->getAttribute("special_npc") == "kerri" )
		{
			my->sprite = INSECTOID_KERRI_HEAD;
		}

		MONSTER_SPOTSND = 291;
		MONSTER_SPOTVAR = 4;
		MONSTER_IDLESND = 285;
		MONSTER_IDLEVAR = 2;
	}
	if ( multiplayer != CLIENT && !MONSTER_INIT )
	{
		auto& rng = my->entity_rng ? *my->entity_rng : local_rng;

		if ( myStats != nullptr )
		{
			if ( strncmp(map.name, "Sokoban", 7) )
			{
				bool boss =
					rng.rand() % 50 == 0 &&
					!my->flags[USERFLAG2] &&
					!myStats->MISC_FLAGS[STAT_FLAG_DISABLE_MINIBOSS];
				if ( (boss || (*cvar_summonBosses && conductGameChallenges[CONDUCT_CHEATS_ENABLED])) 
					&& myStats->getAttribute("special_npc") == ""
					&& myStats->leader_uid == 0 )
				{
					if ( currentlevel <= 20 )
					{
						myStats->setAttribute("special_npc", "kerri");
						strcpy(myStats->name, MonsterData_t::getSpecialNPCName(*myStats).c_str());

						myStats->DEX -= 2;
					}
					else
					{
						myStats->setAttribute("special_npc", "xaz");
						strcpy(myStats->name, MonsterData_t::getSpecialNPCName(*myStats).c_str());

						myStats->HP += 200;
						myStats->MAXHP = myStats->HP;
						myStats->OLDHP = myStats->HP;
						myStats->STR += 10;
						myStats->PER += 10;
						myStats->DEX += 2;
					}
					myStats->LVL = 28;
					boss = true;
				}
			}

			if ( myStats->getAttribute("special_npc") == "xaz" )
			{
				my->sprite = INSECTOID_XAZ_HEAD;
			}
			else if ( myStats->getAttribute("special_npc") == "kerri" )
			{
				my->sprite = INSECTOID_KERRI_HEAD;
			}
			else
			{
				if (myStats->sex == FEMALE) {
					my->sprite = 1057;
				}
				if ( !strncmp(map.name, "Sokoban", 7) || !strncmp(map.name, "The Labyrinth", 13) )
				{
					strcpy(myStats->name, "lesser insectoid");
				}
			}
			if ( !myStats->leader_uid )
			{
				myStats->leader_uid = 0;
			}

			bool lesserMonster = false;
			if ( !strncmp(myStats->name, "lesser insectoid", strlen("lesser insectoid")) )
			{
				lesserMonster = true;
				myStats->HP = 110;
				myStats->MAXHP = myStats->HP;
				myStats->RANDOM_MAXHP = 10;
				myStats->RANDOM_HP = myStats->RANDOM_MAXHP;
				myStats->OLDHP = myStats->HP;
				myStats->STR = 8;
				myStats->RANDOM_STR = 0;
				myStats->DEX = 6;
				myStats->CON = 7;
				myStats->INT = -2;
				myStats->PER = 5;
				myStats->CHR = 5;
				myStats->EXP = 0;
				myStats->LVL = 10;
			}
			// apply random stat increases if set in stat_shared.cpp or editor
			setRandomMonsterStats(myStats, rng);

			// generate 6 items max, less if there are any forced items from boss variants
			int customItemsToGenerate = ITEM_CUSTOM_SLOT_LIMIT;

			// boss variants

			// random effects
			if ( rng.rand() % 8 == 0 && myStats->getAttribute("spawn_no_sleep") == "" )
			{
				myStats->setEffectActive(EFF_ASLEEP, 1);
				myStats->EFFECTS_TIMERS[EFF_ASLEEP] = 1800 + rng.rand() % 1800;
			}

			if ( myStats->getAttribute("special_npc") != "" )
			{
				myStats->clearEffect(EFF_ASLEEP);
				myStats->EFFECTS_TIMERS[EFF_ASLEEP] = 0;
			}

			// generates equipment and weapons if available from editor
			createMonsterEquipment(myStats, rng);

			// create any custom inventory items from editor if available
			createCustomInventory(myStats, customItemsToGenerate, rng);

			// count if any custom inventory items from editor
			int customItems = countCustomItems(myStats); //max limit of 6 custom items per entity.

														 // count any inventory items set to default in edtior
			int defaultItems = countDefaultItems(myStats);

			my->setHardcoreStats(*myStats);

			// always give special spell to insectoid, undroppable.
			newItem(SPELLBOOK_ACID_SPRAY, DECREPIT, 0, 1, MONSTER_ITEM_UNDROPPABLE_APPEARANCE, false, &myStats->inventory);

			// generate the default inventory items for the monster, provided the editor sprite allowed enough default slots
			switch ( defaultItems )
			{
				case 6:
				case 5:
				case 4:
				case 3:
					if ( !lesserMonster && rng.rand() % 20 == 0 )
					{
						newItem(SPELLBOOK_ACID_SPRAY, SERVICABLE, -1 + rng.rand() % 3, 1, rng.rand(), false, &myStats->inventory);
					}
				case 2:
					/*if ( rng.rand() % 2 == 0 )
					{
						newItem(SHORTBOW, SERVICABLE, -1 + rng.rand() % 3, 1, rng.rand(), false, &myStats->inventory);
					}*/
				case 1:
					if ( my->sprite == INSECTOID_XAZ_HEAD )
					{
						newItem(CRYSTAL_SHURIKEN, EXCELLENT, 0, 9, MONSTER_ITEM_UNDROPPABLE_APPEARANCE, false, &myStats->inventory);
					}
					else if ( my->sprite == INSECTOID_KERRI_HEAD )
					{
						// no thrown
					}
					else if ( lesserMonster )
					{
						newItem(IRON_DAGGER, WORN, 0, 1 + rng.rand() % 2, MONSTER_ITEM_UNDROPPABLE_APPEARANCE, false, &myStats->inventory);
					}
					else
					{
						newItem(IRON_DAGGER, WORN, 0, 2 + rng.rand() % 4, MONSTER_ITEM_UNDROPPABLE_APPEARANCE, false, &myStats->inventory);
					}
					break;
				default:
					break;
			}

			if ( lesserMonster )
			{

				//give weapon
				if ( myStats->weapon == nullptr && myStats->EDITOR_ITEMS[ITEM_SLOT_WEAPON] == 1 )
				{
					switch ( rng.rand() % 10 )
					{
						case 0:
							myStats->weapon = newItem(rng.rand() % 2 ? BONE_SPEAR : IRON_SPEAR, static_cast<Status>(DECREPIT + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
						case 1:
						case 2:
						case 3:
						case 4:
							myStats->weapon = newItem(rng.rand() % 2 ? BONE_SHORTBOW : SHORTBOW, SERVICABLE, -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
						case 5:
							if ( rng.rand() % 2 )
							{
								myStats->weapon = newItem(LONGBOW, SERVICABLE, -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							}
							else
							{
								myStats->weapon = newItem(BONE_SHORTBOW, SERVICABLE, -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							}
							break;
						case 6:
						case 7:
							myStats->weapon = newItem(STEEL_SWORD, static_cast<Status>(WORN + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
						case 8:
						case 9:
							myStats->weapon = newItem(STEEL_HALBERD, static_cast<Status>(WORN + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
						default:
							break;
					}
				}

				if ( myStats->shield == nullptr && myStats->EDITOR_ITEMS[ITEM_SLOT_SHIELD] == 1 )
				{
					if ( myStats->weapon && isRangedWeapon(*myStats->weapon) )
					{
						my->monsterGenerateQuiverItem(myStats, lesserMonster);
					}
					else
					{
						// give shield
						switch ( rng.rand() % 10 )
						{
							case 0:
							case 1:
							case 2:
							case 3:
							case 4:
								break;
							case 5:
							case 6:
								myStats->shield = newItem(STEEL_SHIELD, static_cast<Status>(DECREPIT + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							case 7:
							case 8:
							case 9:
								myStats->shield = newItem(rng.rand() % 2 ? BONE_SHIELD : IRON_SHIELD, static_cast<Status>(WORN + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							default:
								break;
						}
					}
				}

				// give cloak
				if ( myStats->cloak == nullptr && myStats->EDITOR_ITEMS[ITEM_SLOT_CLOAK] == 1 )
				{
					switch ( rng.rand() % 10 )
					{
						case 0:
						case 1:
						case 2:
						case 3:
						case 4:
							break;
						case 5:
						case 6:
						case 7:
						case 8:
						case 9:
							myStats->cloak = newItem(CLOAK, static_cast<Status>(WORN + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
					}
				}

				// give booties
				if ( myStats->shoes == nullptr && myStats->EDITOR_ITEMS[ITEM_SLOT_BOOTS] == 1 )
				{
					switch ( rng.rand() % 10 )
					{
						case 0:
						case 1:
							myStats->shoes = newItem(STEEL_BOOTS, static_cast<Status>(DECREPIT + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
						case 2:
						case 3:
						case 4:
						case 5:
						case 6:
							myStats->shoes = newItem(rng.rand() % 2 ? BONE_BOOTS : IRON_BOOTS, static_cast<Status>(DECREPIT + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
						case 7:
						case 8:
						case 9:
							break;
						default:
							break;

					}
				}
			}
			else
			{

				//give weapon
				if ( myStats->weapon == nullptr && myStats->EDITOR_ITEMS[ITEM_SLOT_WEAPON] == 1 )
				{
					if ( my->sprite == INSECTOID_KERRI_HEAD )
					{
						myStats->weapon = newItem(LONGBOW, static_cast<Status>(EXCELLENT), 2, 1, rng.rand(), false, nullptr);
					}
					else if ( my->sprite == INSECTOID_XAZ_HEAD )
					{
						myStats->weapon = newItem(CRYSTAL_SWORD, static_cast<Status>(EXCELLENT), 1, 1, rng.rand(), false, nullptr);
					}
					else
					{
						switch ( rng.rand() % 20 )
						{
							case 0:
							case 1:
								//10%
								myStats->weapon = newItem(rng.rand() % 2 ? BONE_SHORTBOW : SHORTBOW, static_cast<Status>(SERVICABLE + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							case 2:
							case 3:
							case 4:
								//15%
								myStats->weapon = newItem(LONGBOW, static_cast<Status>(SERVICABLE + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							case 5:
							case 6:
								//10%
								myStats->weapon = newItem(COMPOUND_BOW, static_cast<Status>(SERVICABLE + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							case 7:
							case 8:
								//10%
								myStats->weapon = newItem(STEEL_SWORD, static_cast<Status>(SERVICABLE + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							case 9:
							case 10:
							case 11:
							case 12:
							case 13:
								//25%
								myStats->weapon = newItem(STEEL_HALBERD, static_cast<Status>(SERVICABLE + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							case 14:
							case 15:
							case 16:
								//15%
								myStats->weapon = newItem(CRYSTAL_SWORD, static_cast<Status>(WORN + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							case 17:
							case 18:
							case 19:
								//15%
								myStats->weapon = newItem(CRYSTAL_SPEAR, static_cast<Status>(WORN + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
						}
					}
				}

				if ( myStats->shield == nullptr && myStats->EDITOR_ITEMS[ITEM_SLOT_SHIELD] == 1 )
				{
					if ( myStats->weapon && isRangedWeapon(*myStats->weapon) )
					{
						my->monsterGenerateQuiverItem(myStats, lesserMonster);
					}
					else
					{
						// give shield
						switch ( rng.rand() % 20 )
						{
							case 0:
							case 1:
							case 2:
							case 3:
							case 4:
							case 5:
							case 6:
							case 7:
								myStats->shield = newItem(STEEL_SHIELD, static_cast<Status>(DECREPIT + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							case 8:
							case 9:
							case 10:
							case 11:
								myStats->shield = newItem(BONE_SHIELD, static_cast<Status>(WORN + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							case 18:
								myStats->shield = newItem(CRYSTAL_SHIELD, static_cast<Status>(DECREPIT + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							case 19:
								myStats->shield = newItem(CRYSTAL_SHIELD, static_cast<Status>(WORN + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
								break;
							default:
								break;
						}
					}
				}

				// give cloak
				if ( myStats->cloak == nullptr && myStats->EDITOR_ITEMS[ITEM_SLOT_CLOAK] == 1 )
				{
					switch ( rng.rand() % 10 )
					{
						case 0:
						case 1:
						case 2:
						case 3:
						case 4:
							break;
						case 5:
						case 6:
						case 7:
						case 8:
						case 9:
							myStats->cloak = newItem(CLOAK, static_cast<Status>(WORN + rng.rand() % 2), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
					}
				}

				// give helmet
				/*if ( myStats->helmet == nullptr && myStats->EDITOR_ITEMS[ITEM_SLOT_HELM] == 1 )
				{
					switch ( rng.rand() % 10 )
					{
						case 0:
						case 1:
						case 2:
							break;
						case 3:
						case 4:
							myStats->helmet = newItem(HAT_PHRYGIAN, WORN, -1 + rng.rand() % 3, 1, 0, false, nullptr);
							break;
						case 5:
							myStats->helmet = newItem(HAT_WIZARD, WORN, -1 + rng.rand() % 3, 1, 0, false, nullptr);
							break;
						case 6:
						case 7:
							myStats->helmet = newItem(LEATHER_HELM, WORN, -1 + rng.rand() % 3, 1, 0, false, nullptr);
							break;
						case 8:
						case 9:
							myStats->helmet = newItem(IRON_HELM, WORN, -1 + rng.rand() % 3, 1, 0, false, nullptr);
							break;
					}
				}*/

				// give armor
				/*if ( myStats->breastplate == nullptr && myStats->EDITOR_ITEMS[ITEM_SLOT_ARMOR] == 1 )
				{
					switch ( rng.rand() % 10 )
					{
						case 0:
						case 1:
						case 2:
						case 3:
						case 4:
						case 5:
						case 6:
						case 7:
							break;
						case 8:
							myStats->breastplate = newItem(IRON_BREASTPIECE, static_cast<Status>(DECREPIT + rng.rand() % 4), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
						case 9:
							myStats->breastplate = newItem(STEEL_BREASTPIECE, static_cast<Status>(DECREPIT + rng.rand() % 4), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
					}
				}*/

				// give booties
				if ( myStats->shoes == nullptr && myStats->EDITOR_ITEMS[ITEM_SLOT_BOOTS] == 1 )
				{
					switch ( rng.rand() % 20 )
					{
						case 0:
						case 1:
						case 2:
							myStats->shoes = newItem(STEEL_BOOTS, static_cast<Status>(DECREPIT + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
						case 3:
						case 4:
						case 5:
						case 6:
							myStats->shoes = newItem(BONE_BOOTS, static_cast<Status>(DECREPIT + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
						case 19:
							myStats->shoes = newItem(CRYSTAL_BOOTS, static_cast<Status>(WORN + rng.rand() % 3), -1 + rng.rand() % 3, 1, rng.rand(), false, nullptr);
							break;
						default:
							break;

					}
				}
			}
		}
	}

	// torso
	Entity* entity = newEntity(getInsectoidBodySprite(my, LIMB_HUMANOID_TORSO), 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->scalex = 1.01;
	entity->scaley = 1.01;
	entity->scalez = 1.01;
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[INSECTOID][1][0]; // 0
	entity->focaly = limbs[INSECTOID][1][1]; // 0
	entity->focalz = limbs[INSECTOID][1][2]; // 0
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// right leg
	entity = newEntity(getInsectoidBodySprite(my, LIMB_HUMANOID_RIGHTLEG), 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[INSECTOID][2][0]; // 0
	entity->focaly = limbs[INSECTOID][2][1]; // 0
	entity->focalz = limbs[INSECTOID][2][2]; // 2
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// left leg
	entity = newEntity(getInsectoidBodySprite(my, LIMB_HUMANOID_LEFTLEG), 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[INSECTOID][3][0]; // 0
	entity->focaly = limbs[INSECTOID][3][1]; // 0
	entity->focalz = limbs[INSECTOID][3][2]; // 2
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// right arm
	entity = newEntity(getInsectoidBodySprite(my, LIMB_HUMANOID_RIGHTARM), 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[INSECTOID][4][0]; // 0
	entity->focaly = limbs[INSECTOID][4][1]; // 0
	entity->focalz = limbs[INSECTOID][4][2]; // 1.5
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// left arm
	entity = newEntity(getInsectoidBodySprite(my, LIMB_HUMANOID_LEFTARM), 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[INSECTOID][5][0]; // 0
	entity->focaly = limbs[INSECTOID][5][1]; // 0
	entity->focalz = limbs[INSECTOID][5][2]; // 1.5
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// world weapon
	entity = newEntity(-1, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->noColorChangeAllyLimb = 1.0;
	entity->focalx = limbs[INSECTOID][6][0]; // 1.5
	entity->focaly = limbs[INSECTOID][6][1]; // 0
	entity->focalz = limbs[INSECTOID][6][2]; // -.5
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	entity->pitch = .25;
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// shield
	entity = newEntity(-1, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->noColorChangeAllyLimb = 1.0;
	entity->focalx = limbs[INSECTOID][7][0]; // 2
	entity->focaly = limbs[INSECTOID][7][1]; // 0
	entity->focalz = limbs[INSECTOID][7][2]; // 0
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// cloak
	entity = newEntity(-1, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->noColorChangeAllyLimb = 1.0;
	entity->focalx = limbs[INSECTOID][8][0]; // 0
	entity->focaly = limbs[INSECTOID][8][1]; // 0
	entity->focalz = limbs[INSECTOID][8][2]; // 4
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// helmet
	entity = newEntity(-1, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->scalex = 1.01;
	entity->scaley = 1.01;
	entity->scalez = 1.01;
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->noColorChangeAllyLimb = 1.0;
	entity->focalx = limbs[INSECTOID][9][0]; // 0
	entity->focaly = limbs[INSECTOID][9][1]; // 0
	entity->focalz = limbs[INSECTOID][9][2]; // -2
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// mask
	entity = newEntity(-1, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->noColorChangeAllyLimb = 1.0;
	entity->focalx = limbs[INSECTOID][10][0]; // 0
	entity->focaly = limbs[INSECTOID][10][1]; // 0
	entity->focalz = limbs[INSECTOID][10][2]; // .25
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// additional limb 1
	entity = newEntity(-1, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 1;
	entity->sizey = 1;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[INSECTOID][11][0];
	entity->focaly = limbs[INSECTOID][11][1];
	entity->focalz = limbs[INSECTOID][11][2];
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// additional limb 2
	entity = newEntity(-1, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 1;
	entity->sizey = 1;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[INSECTOID][12][0];
	entity->focaly = limbs[INSECTOID][12][1];
	entity->focalz = limbs[INSECTOID][12][2];
	entity->behavior = &actInsectoidLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	if ( multiplayer == CLIENT || MONSTER_INIT )
	{
		return;
	}
}

void actInsectoidLimb(Entity* my)
{
	my->actMonsterLimb(true);
}

void insectoidDie(Entity* my)
{
	Entity* gib = spawnGib(my);
	gib->sprite = my->sprite;
	gib->skill[5] = 1; // poof
	serverSpawnGibForClient(gib);
	for ( int c = 0; c < 10; c++ )
	{
		Entity* gib = spawnGib(my);
		serverSpawnGibForClient(gib);
	}

	my->spawnBlood(212);

	playSoundEntity(my, 287 + local_rng.rand() % 4, 128);

	my->removeMonsterDeathNodes();

	list_RemoveNode(my->mynode);
	return;
}

#define INSECTOIDWALKSPEED .13

void insectoidMoveBodyparts(Entity* my, Stat* myStats, double dist)
{
	node_t* node;
	Entity* entity = nullptr, *entity2 = nullptr;
	Entity* rightbody = nullptr;
	Entity* weaponarm = nullptr;
	Entity* torso = nullptr;
	int bodypart;
	bool wearingring = false;
	bool debugModel = monsterDebugModels(my, &dist);
	/*if ( keystatus[SDLK_g] )
	{
		keystatus[SDLK_g] = 0;
		if ( my->sprite == 1057 )
		{
			myStats->setAttribute("special_npc", "kerri");
			my->sprite = INSECTOID_KERRI_HEAD;
		}
		else if ( my->sprite == INSECTOID_KERRI_HEAD )
		{
			myStats->setAttribute("special_npc", "xaz");
			my->sprite = INSECTOID_XAZ_HEAD;
		}
		else if ( my->sprite == INSECTOID_XAZ_HEAD )
		{
			myStats->setAttribute("special_npc", "");
			my->sprite = 455;
		}
		else
		{
			myStats->setAttribute("special_npc", "");
			my->sprite = 1057;
		}
	}*/

	if ( multiplayer != CLIENT )
	{
		if ( myStats->getAttribute("special_npc") == "xaz" )
		{
			my->sprite = INSECTOID_XAZ_HEAD;
			myStats->setEffectActive(EFF_LEVITATING, 1);
			myStats->EFFECTS_TIMERS[EFF_LEVITATING] = 0;
		}
		else if ( myStats->getAttribute("special_npc") == "kerri" )
		{
			my->sprite = INSECTOID_KERRI_HEAD;
			if ( myStats->getAttributeInt("insectoid_summon") > 0 )
			{
				myStats->modifyAttributeInt("insectoid_summon", -1);
				myStats->setAttributeInt("insectoid_summon", std::max(0, myStats->getAttributeInt("insectoid_summon")));
			}
		}
	}

	bool insectoidLevitating = my->sprite == INSECTOID_XAZ_HEAD || (myStats && myStats->getEffectActive(EFF_FLUTTER));

	// set invisibility //TODO: isInvisible()?
	if ( multiplayer != CLIENT )
	{
		if ( myStats->ring != nullptr )
			if ( myStats->ring->type == RING_INVISIBILITY )
			{
				wearingring = true;
			}
		if ( myStats->cloak != nullptr )
			if ( myStats->cloak->type == CLOAK_INVISIBILITY )
			{
				wearingring = true;
			}
		if ( myStats->getEffectActive(EFF_INVISIBLE) || wearingring == true )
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
			my->z = 2.5;
			my->pitch = PI / 4;
		}
		else
		{
			my->z = 0;
			if ( my->monsterAttack == 0 )
			{
				my->pitch = 0;
			}
		}
		my->creatureHandleLiftZ();
	}

	Entity* shieldarm = nullptr;
	Entity* additionalLimb = nullptr;
	Entity* helmet = nullptr;

	//Move bodyparts
	for (bodypart = 0, node = my->children.first; node != nullptr; node = node->next, bodypart++)
	{
		if ( bodypart < LIMB_HUMANOID_TORSO )
		{
			// post-swing head animation. client doesn't need to adjust the entity pitch, server will handle.
			if ( (my->monsterAttack != MONSTER_POSE_MAGIC_WINDUP3 && my->monsterAttack != MONSTER_POSE_SPECIAL_WINDUP1)
				&& bodypart == 1 && multiplayer != CLIENT )
			{
				limbAnimateToLimit(my, ANIMATE_PITCH, 0.1, 0, false, 0.0);
			}
			continue;
		}
		entity = (Entity*)node->element;
		entity->x = my->x;
		entity->y = my->y;
		entity->z = my->z;
		if ( (my->monsterAttack == MONSTER_POSE_MAGIC_WINDUP1 ) && bodypart == LIMB_HUMANOID_RIGHTARM )
		{
			// don't let the creatures's yaw move the casting arm
		}
		else
		{
			entity->yaw = my->yaw;
		}

		if ( bodypart == LIMB_HUMANOID_RIGHTLEG || bodypart == LIMB_HUMANOID_LEFTARM )
		{
			if ( bodypart == LIMB_HUMANOID_RIGHTLEG )
			{
				rightbody = (Entity*)node->next->element;
			}

			node_t* shieldNode = list_Node(&my->children, LIMB_HUMANOID_SHIELD);
			Entity* shield = nullptr;
			if ( shieldNode )
			{
				shield = (Entity*)shieldNode->element;
			}

			if ( bodypart == LIMB_HUMANOID_LEFTARM && 
				(my->monsterSpecialState == INSECTOID_ACID && my->monsterAttack != 0)
				&& !(shield && !shield->flags[INVISIBLE]) )
			{
				Entity* weaponarm = nullptr;
				// leftarm follows the right arm during special acid attack
				node_t* weaponarmNode = list_Node(&my->children, LIMB_HUMANOID_RIGHTARM);
				if ( weaponarmNode )
				{
					weaponarm = (Entity*)weaponarmNode->element;
				}
				else
				{
					return;
				}
				entity->pitch = weaponarm->pitch;
				entity->roll = -weaponarm->roll;
			}
			else if ( insectoidLevitating )
			{
				double limbSpeed = 0.03;
				// hands stationary, legs pitched back and little swing.
				if ( bodypart == LIMB_HUMANOID_LEFTARM ) // left arm
				{
					if ( entity->pitch < 0 )
					{
						entity->pitch += 1 / fmax(limbSpeed * .1, 10.0);
						if ( entity->pitch > 0 )
						{
							entity->pitch = 0;
						}
					}
					else if ( entity->pitch > 0 )
					{
						entity->pitch -= 1 / fmax(limbSpeed * .1, 10.0);
						if ( entity->pitch < 0 )
						{
							entity->pitch = 0;
						}
					}
				}
				else if ( bodypart == LIMB_HUMANOID_RIGHTLEG )
				{
					if ( entity->pitch < 0 )
					{
						entity->pitch += 5 * limbSpeed * INSECTOIDWALKSPEED; // speed up to reach target.
					}
					if ( !rightbody->skill[3] )
					{
						entity->pitch -= limbSpeed * INSECTOIDWALKSPEED;
						if ( entity->pitch < PI / 6.f )
						{
							entity->pitch = PI / 6.f;
						}
					}
					else
					{
						entity->pitch += limbSpeed * INSECTOIDWALKSPEED;
						if ( entity->pitch > PI / 3.f )
						{
							entity->pitch = PI / 3.f;
						}
					}
				}
			}
			else
			{
				my->humanoidAnimateWalk(entity, node, bodypart, INSECTOIDWALKSPEED, dist, 0.4);
			}
		}
		else if ( bodypart == LIMB_HUMANOID_LEFTLEG || bodypart == LIMB_HUMANOID_RIGHTARM || bodypart == LIMB_HUMANOID_CLOAK )
		{
			// left leg, right arm, cloak.
			if ( bodypart == LIMB_HUMANOID_RIGHTARM )
			{
				weaponarm = entity;
				if ( my->monsterAttack > 0 )
				{
					//Entity* rightbody = nullptr;
					//// set rightbody to left leg.
					//node_t* rightbodyNode = list_Node(&my->children, LIMB_HUMANOID_LEFTLEG);
					//if ( rightbodyNode )
					//{
					//	rightbody = (Entity*)rightbodyNode->element;
					//}
					//else
					//{
					//	return;
					//}

					if ( my->monsterAttack == MONSTER_POSE_RANGED_WINDUP3 )
					{
						if ( my->monsterAttackTime == 0 )
						{
							// init rotations
							weaponarm->pitch = 0;
							my->monsterArmbended = 0;
							my->monsterWeaponYaw = 0;
							weaponarm->roll = 0;
							weaponarm->skill[1] = 0;
							createParticleDot(my);
						}

						limbAnimateToLimit(weaponarm, ANIMATE_PITCH, -0.25, 5 * PI / 4, false, 0.0);

						if ( my->monsterAttackTime >= 3 * ANIMATE_DURATION_WINDUP / (monsterGlobalAnimationMultiplier / 10.0) )
						{
							if ( multiplayer != CLIENT )
							{
								my->attack(MONSTER_POSE_INSECTOID_DOUBLETHROW, 0, nullptr);
							}
						}
					}
					// vertical throw
					else if ( my->monsterAttack == MONSTER_POSE_INSECTOID_DOUBLETHROW )
					{
						if ( weaponarm->pitch >= 3 * PI / 2 )
						{
							my->monsterArmbended = 1;
						}

						if ( weaponarm->skill[1] == 0 )
						{
							// chop forwards
							if ( limbAnimateToLimit(weaponarm, ANIMATE_PITCH, 0.4, PI / 3, false, 0.0) )
							{
								weaponarm->skill[1] = 1;
							}
						}
						else if ( weaponarm->skill[1] == 1 )
						{
							// return to neutral
							if ( limbAnimateToLimit(weaponarm, ANIMATE_PITCH, -0.25, 7 * PI / 4, false, 0.0) )
							{
								weaponarm->skill[0] = rightbody->skill[0];
								my->monsterWeaponYaw = 0;
								weaponarm->pitch = rightbody->pitch;
								weaponarm->roll = 0;
								my->monsterArmbended = 0;

								if ( multiplayer != CLIENT && my->monsterSpecialState == INSECTOID_DOUBLETHROW_FIRST )
								{
									my->monsterSpecialState = INSECTOID_DOUBLETHROW_SECOND;
									my->attack(MONSTER_POSE_RANGED_WINDUP3, 0, nullptr);
								}
								else
								{
									my->monsterAttack = 0;
								}
							}
						}
						++my->monsterAttackTime;
					}
					else if ( my->monsterAttack == MONSTER_POSE_MAGIC_WINDUP3
						|| my->monsterAttack == MONSTER_POSE_SPECIAL_WINDUP1 )
					{
						if ( my->monsterAttackTime == 0 )
						{
							// init rotations
							weaponarm->pitch = 0;
							my->monsterArmbended = 0;
							my->monsterWeaponYaw = 0;
							weaponarm->roll = 0;
							weaponarm->skill[1] = 0;
							createParticleDot(my);
							// play casting sound
							playSoundEntityLocal(my, 170, 64);
							if ( my->monsterAttack == MONSTER_POSE_SPECIAL_WINDUP1 )
							{
								playSoundEntityLocal(my, 887, 128);
							}
							// monster scream
							playSoundEntityLocal(my, MONSTER_SPOTSND + 1, 128);
							if ( multiplayer != CLIENT )
							{
								myStats->setEffectActive(EFF_ROOTED, 1);
								myStats->EFFECTS_TIMERS[EFF_ROOTED] = 50;
							}
						}

						if ( my->monsterAttackTime >= 6 * ANIMATE_DURATION_WINDUP / (monsterGlobalAnimationMultiplier / 10.0) )
						{
							if ( my->monsterAttack == MONSTER_POSE_SPECIAL_WINDUP1 )
							{
								if ( multiplayer != CLIENT )
								{
									limbAnimateToLimit(my, ANIMATE_WEAPON_YAW, -0.25, 0.0, false, 0.0);

									if ( my->monsterAttackTime == 6 * ANIMATE_DURATION_WINDUP / (monsterGlobalAnimationMultiplier / 10.0)
										|| my->monsterAttackTime == 7 * ANIMATE_DURATION_WINDUP / (monsterGlobalAnimationMultiplier / 10.0)
										|| my->monsterAttackTime == 8 * ANIMATE_DURATION_WINDUP / (monsterGlobalAnimationMultiplier / 10.0) )
									{
										int numFollowers = 0;
										for ( node_t* node = map.creatures->first; node; node = node->next )
										{
											if ( Entity* entity = (Entity*)node->element )
											{
												if ( entity->getStats() && entity->getStats()->leader_uid == my->getUID() )
												{
													++numFollowers;
												}
											}
										}

										if ( numFollowers < 3 )
										{
											if ( Entity* monster = summonMonster(SCARAB, my->x, my->y) )
											{
												playSoundEntity(monster, 893, 128);
												if ( Stat* monsterstats = monster->getStats() )
												{
													monsterstats->setAttribute("SCARAB_GREATER_CURSE", "1");
													monsterstats->MISC_FLAGS[STAT_FLAG_XP_PERCENT_AWARD] = 25;
													monster->parent = my->getUID();
													monsterstats->leader_uid = my->getUID();
													monsterstats->CHR = -4;
													createParticleFociDark(monster, SPELL_NONE, true, true);
												}
											}
										}
									}
								}
								if ( limbAnimateToLimit(weaponarm, ANIMATE_PITCH, 0.1, 0.0, false, 0.0)
									|| my->monsterAttackTime >= 9 * ANIMATE_DURATION_WINDUP / (monsterGlobalAnimationMultiplier / 10.0) )
								{
									my->monsterAttack = 0;
									weaponarm->skill[0] = rightbody->skill[0];
									weaponarm->pitch = rightbody->pitch;
									weaponarm->roll = 0;
									my->monsterArmbended = 0;
								}
							}
							else
							{
								if ( multiplayer != CLIENT )
								{
									my->attack(MONSTER_POSE_MELEE_WINDUP1, 0, nullptr);
								}
							}
						}
						else
						{
							limbAnimateToLimit(weaponarm, ANIMATE_PITCH, -0.25, 5 * PI / 4, false, 0.0);
							if ( multiplayer != CLIENT )
							{
								// move the head and weapon yaw
								limbAnimateToLimit(my, ANIMATE_PITCH, -0.1, 15 * PI / 8, true, 0.1);
								limbAnimateToLimit(my, ANIMATE_WEAPON_YAW, 0.25, 4 * PI / 8, false, 0.0);
							}
						}
					}
					else
					{
						my->handleWeaponArmAttack(entity);
					}
				}
			}
			else if ( bodypart == LIMB_HUMANOID_CLOAK )
			{
				entity->pitch = entity->fskill[0];
			}

			if ( insectoidLevitating )
			{
				// hands stationary, legs pitched back and little swing.
				double limbSpeed = 0.03;
				if ( bodypart == LIMB_HUMANOID_RIGHTARM && (MONSTER_ATTACK == 0 && MONSTER_ATTACKTIME == 0) ) // right arm relaxed, not attacking.
				{
					entity->skill[0] = rightbody->skill[0];
					if ( entity->pitch < 0 )
					{
						entity->pitch += 1 / fmax(limbSpeed * .1, 10.0);
						if ( entity->pitch > 0 )
						{
							entity->pitch = 0;
						}
					}
					else if ( entity->pitch > 0 )
					{
						entity->pitch -= 1 / fmax(limbSpeed * .1, 10.0);
						if ( entity->pitch < 0 )
						{
							entity->pitch = 0;
						}
					}
				}
				else if ( bodypart == LIMB_HUMANOID_LEFTLEG ) // leftleg
				{
					if ( entity->pitch < 0 )
					{
						entity->pitch += 5 * limbSpeed * INSECTOIDWALKSPEED; // speed up to reach target.
					}
					entity->skill[0] = 1;
					if ( entity->skill[3] == 1 ) // throwaway skill.
					{
						entity->pitch -= limbSpeed * INSECTOIDWALKSPEED;
						if ( entity->pitch < PI / 6.f )
						{
							entity->skill[3] = 0;
							entity->pitch = PI / 6.f;
						}
					}
					else
					{
						entity->pitch += limbSpeed * INSECTOIDWALKSPEED;
						if ( entity->pitch > PI / 3.f )
						{
							entity->skill[3] = 1;
							entity->pitch = PI / 3.f;
						}
					}
				}

				if ( bodypart == LIMB_HUMANOID_CLOAK )
				{
					if ( fabs(my->vel_x) > 0.1 || fabs(my->vel_y) > 0.1 )
					{
						if ( entity->skill[0] == 0 )
						{
							entity->pitch -= dist * INSECTOIDWALKSPEED * 0.05;
							if ( entity->pitch < -PI / 4.0 )
							{
								entity->skill[0] = 1;
							}
						}
						else
						{
							entity->pitch += dist * INSECTOIDWALKSPEED * 0.05;
							if ( entity->pitch > -PI / 8.0 )
							{
								entity->skill[0] = 0;
							}
						}
					}
					else
					{
						entity->pitch += INSECTOIDWALKSPEED / 5;
						entity->pitch = std::min(entity->pitch, 0.0);
					}
				}
			}
			else
			{
				my->humanoidAnimateWalk(entity, node, bodypart, INSECTOIDWALKSPEED, dist, 0.4);
			}

			if ( bodypart == LIMB_HUMANOID_CLOAK )
			{
				entity->fskill[0] = entity->pitch;
				entity->roll = my->roll - fabs(entity->pitch) / 2;
				entity->pitch = 0;
			}
		}
		switch ( bodypart )
		{
			// torso
			case LIMB_HUMANOID_TORSO:
				torso = entity;
				entity->scalex = 1.0;
				entity->scaley = 1.0;
				entity->scalez = 1.0;
				entity->focalx = limbs[INSECTOID][1][0];
				entity->focaly = limbs[INSECTOID][1][1];
				entity->focalz = limbs[INSECTOID][1][2];
				if ( multiplayer != CLIENT )
				{
					if ( myStats->breastplate == nullptr || !itemModel(myStats->breastplate, false, my) )
					{
						entity->sprite = getInsectoidBodySprite(my, bodypart);
					}
					else
					{
						entity->sprite = itemModel(myStats->breastplate, false, my);
						entity->scalex = 0.9;
						// shrink the width of the breastplate
						entity->scaley = 0.9;
					}
					if ( multiplayer == SERVER )
					{
						// update sprites for clients
						if ( entity->ticks >= *cvar_entity_bodypart_sync_tick )
						{
							bool updateBodypart = false;
							if ( entity->skill[10] != entity->sprite )
							{
								entity->skill[10] = entity->sprite;
								updateBodypart = true;
							}
							if ( entity->getUID() % (TICKS_PER_SECOND * 10) == ticks % (TICKS_PER_SECOND * 10) )
							{
								updateBodypart = true;
							}
							if ( updateBodypart )
							{
								serverUpdateEntityBodypart(my, bodypart);
							}
						}
					}
				}
				else if ( multiplayer == CLIENT )
				{
					if ( entity->sprite != 458 && entity->sprite != 1060 
						&& entity->sprite != 2695 && entity->sprite != 2705 )
					{
						entity->scalex = 0.9;
						// shrink the width of the breastplate
						entity->scaley = 0.9;
					}
					else
					{
						entity->scalex = 1;
						entity->scaley = 1;
					}
				}
				my->setHumanoidLimbOffset(entity, INSECTOID, LIMB_HUMANOID_TORSO);
				break;
			// right leg
			case LIMB_HUMANOID_RIGHTLEG:
				if ( multiplayer != CLIENT )
				{
					if ( myStats->shoes == nullptr )
					{
						entity->sprite = getInsectoidBodySprite(my, bodypart);
					}
					else
					{
						my->setBootSprite(entity, SPRITE_BOOT_RIGHT_OFFSET);
					}
					if ( multiplayer == SERVER )
					{
						// update sprites for clients
						if ( entity->ticks >= *cvar_entity_bodypart_sync_tick )
						{
							bool updateBodypart = false;
							if ( entity->skill[10] != entity->sprite )
							{
								entity->skill[10] = entity->sprite;
								updateBodypart = true;
							}
							if ( entity->getUID() % (TICKS_PER_SECOND * 10) == ticks % (TICKS_PER_SECOND * 10) )
							{
								updateBodypart = true;
							}
							if ( updateBodypart )
							{
								serverUpdateEntityBodypart(my, bodypart);
							}
						}
					}
				}
				entity->focalx = limbs[INSECTOID][2][0];
				entity->focaly = limbs[INSECTOID][2][1];
				entity->focalz = limbs[INSECTOID][2][2];
				my->setHumanoidLimbOffset(entity, INSECTOID, LIMB_HUMANOID_RIGHTLEG);
				if ( insectoidLevitating )
				{
					entity->z += 1;
				}
				break;
			// left leg
			case LIMB_HUMANOID_LEFTLEG:
				if ( multiplayer != CLIENT )
				{
					if ( myStats->shoes == nullptr )
					{
						entity->sprite = getInsectoidBodySprite(my, bodypart);
					}
					else
					{
						my->setBootSprite(entity, SPRITE_BOOT_LEFT_OFFSET);
					}
					if ( multiplayer == SERVER )
					{
						// update sprites for clients
						if ( entity->ticks >= *cvar_entity_bodypart_sync_tick )
						{
							bool updateBodypart = false;
							if ( entity->skill[10] != entity->sprite )
							{
								entity->skill[10] = entity->sprite;
								updateBodypart = true;
							}
							if ( entity->getUID() % (TICKS_PER_SECOND * 10) == ticks % (TICKS_PER_SECOND * 10) )
							{
								updateBodypart = true;
							}
							if ( updateBodypart )
							{
								serverUpdateEntityBodypart(my, bodypart);
							}
						}
					}
				}
				entity->focalx = limbs[INSECTOID][3][0];
				entity->focaly = limbs[INSECTOID][3][1];
				entity->focalz = limbs[INSECTOID][3][2];
				my->setHumanoidLimbOffset(entity, INSECTOID, LIMB_HUMANOID_LEFTLEG);
				if ( insectoidLevitating )
				{
					entity->z += 1;
				}
				break;
			// right arm
			case LIMB_HUMANOID_RIGHTARM:
			{
				if ( multiplayer != CLIENT )
				{
					if ( myStats->gloves == nullptr )
					{
						entity->sprite = getInsectoidBodySprite(my, bodypart);
					}
					else
					{
						if ( setGloveSprite(myStats, entity, SPRITE_GLOVE_RIGHT_OFFSET) != 0 )
						{
							// successfully set sprite for the human model
						}
					}
					if ( multiplayer == SERVER )
					{
						// update sprites for clients
						if ( entity->ticks >= *cvar_entity_bodypart_sync_tick )
						{
							bool updateBodypart = false;
							if ( entity->skill[10] != entity->sprite )
							{
								entity->skill[10] = entity->sprite;
								updateBodypart = true;
							}
							if ( entity->getUID() % (TICKS_PER_SECOND * 10) == ticks % (TICKS_PER_SECOND * 10) )
							{
								updateBodypart = true;
							}
							if ( updateBodypart )
							{
								serverUpdateEntityBodypart(my, bodypart);
							}
						}
					}
				}

				if ( multiplayer == CLIENT )
				{
					if ( entity->skill[7] == 0 )
					{
						if ( entity->sprite == 1055 || entity->sprite == 453
							|| entity->sprite == 2689 || entity->sprite == 2699 )
						{
							// these are the default arms.
							// chances are they may be wrong if sent by the server, 
						}
						else
						{
							// otherwise we're being sent gloves armor etc so it's probably right.
							entity->skill[7] = entity->sprite;
						}
					}
					if ( entity->skill[7] == 0 )
					{
						// we set this ourselves until proper initialisation.
						entity->sprite = getInsectoidBodySprite(my, bodypart);
					}
					else
					{
						entity->sprite = entity->skill[7];
					}
				}

				node_t* weaponNode = list_Node(&my->children, LIMB_HUMANOID_WEAPON);
				if ( weaponNode )
				{
					Entity* weapon = (Entity*)weaponNode->element;
					if ( (MONSTER_ARMBENDED || (weapon->flags[INVISIBLE] && my->monsterState == MONSTER_STATE_WAIT))
						&& !(insectoidLevitating && (MONSTER_ATTACK == 0 && MONSTER_ATTACKTIME == 0)) )
					{
						// if weapon invisible and I'm not attacking, relax arm.
						entity->focalx = limbs[INSECTOID][4][0]; // 0
						entity->focaly = limbs[INSECTOID][4][1]; // 0
						entity->focalz = limbs[INSECTOID][4][2]; // 2
						//entity->sprite = my->sprite == 1057 ? 1055 : 453;
					}
					else
					{
						// else flex arm.
						entity->focalx = limbs[INSECTOID][4][0] + 0.75;
						entity->focaly = limbs[INSECTOID][4][1];
						entity->focalz = limbs[INSECTOID][4][2] - 0.75;
						//entity->sprite = my->sprite == 1057 ? 1056 : 454;
						if ( entity->sprite == 1055 )
						{
							entity->sprite = 1056;
						}
						else if ( entity->sprite == 453 )
						{
							entity->sprite = 454;
						}
						else if ( entity->sprite != 1056 && entity->sprite != 454
							&& entity->sprite != 2691 && entity->sprite != 2701 )
						{
							entity->sprite += 2;
						}
					}
				}
				my->setHumanoidLimbOffset(entity, INSECTOID, LIMB_HUMANOID_RIGHTARM);
				entity->yaw += MONSTER_WEAPONYAW;
				break;
			}
			// left arm
			case LIMB_HUMANOID_LEFTARM:
			{
				if ( multiplayer != CLIENT )
				{
					if ( myStats->gloves == nullptr )
					{
						entity->sprite = getInsectoidBodySprite(my, bodypart);
					}
					else
					{
						if ( setGloveSprite(myStats, entity, SPRITE_GLOVE_LEFT_OFFSET) != 0 )
						{
							// successfully set sprite for the human model
						}
					}
					if ( multiplayer == SERVER )
					{
						// update sprites for clients
						if ( entity->ticks >= *cvar_entity_bodypart_sync_tick )
						{
							bool updateBodypart = false;
							if ( entity->skill[10] != entity->sprite )
							{
								entity->skill[10] = entity->sprite;
								updateBodypart = true;
							}
							if ( entity->getUID() % (TICKS_PER_SECOND * 10) == ticks % (TICKS_PER_SECOND * 10) )
							{
								updateBodypart = true;
							}
							if ( updateBodypart )
							{
								serverUpdateEntityBodypart(my, bodypart);
							}
						}
					}
				}

				if ( multiplayer == CLIENT )
				{
					if ( entity->skill[7] == 0 )
					{
						if ( entity->sprite == 1053 || entity->sprite == 451
							|| entity->sprite == 2688 || entity->sprite == 2698 )
						{
							// these are the default arms.
							// chances are they may be wrong if sent by the server, 
						}
						else
						{
							// otherwise we're being sent gloves armor etc so it's probably right.
							entity->skill[7] = entity->sprite;
						}
					}
					if ( entity->skill[7] == 0 )
					{
						// we set this ourselves until proper initialisation.
						entity->sprite = getInsectoidBodySprite(my, bodypart);
					}
					else
					{
						entity->sprite = entity->skill[7];
					}
				}

				shieldarm = entity;
				node_t* shieldNode = list_Node(&my->children, LIMB_HUMANOID_SHIELD);
				if ( shieldNode )
				{
					Entity* shield = (Entity*)shieldNode->element;
					if ( shield->flags[INVISIBLE] && my->monsterState == MONSTER_STATE_WAIT
						&& !insectoidLevitating )
					{
						entity->focalx = limbs[INSECTOID][5][0]; // 0
						entity->focaly = limbs[INSECTOID][5][1]; // 0
						entity->focalz = limbs[INSECTOID][5][2]; // 2
						//entity->sprite = my->sprite == 1057 ? 1053 : 451;
					}
					else
					{
						entity->focalx = limbs[INSECTOID][5][0] + 0.75;
						entity->focaly = limbs[INSECTOID][5][1];
						entity->focalz = limbs[INSECTOID][5][2] - 0.75;
						//entity->sprite = my->sprite == 1057 ? 1054 : 452;
						if ( entity->sprite == 1053 )
						{
							entity->sprite = 1054;
						}
						else if ( entity->sprite == 451 )
						{
							entity->sprite = 452;
						}
						else if ( entity->sprite != 1054 && entity->sprite != 452
							&& entity->sprite != 2690 && entity->sprite != 2700 )
						{
							entity->sprite += 2;
						}
					}
				}
				my->setHumanoidLimbOffset(entity, INSECTOID, LIMB_HUMANOID_LEFTARM);
				if ( my->monsterDefend && my->monsterAttack == 0 )
				{
					MONSTER_SHIELDYAW = PI / 5;
				}
				else
				{
					MONSTER_SHIELDYAW = 0;
				}
				entity->yaw += MONSTER_SHIELDYAW;
				break;
			}
			// weapon
			case LIMB_HUMANOID_WEAPON:
				if ( multiplayer != CLIENT )
				{
					if ( myStats->weapon == nullptr || myStats->getEffectActive(EFF_INVISIBLE) || wearingring ) //TODO: isInvisible()?
					{
						entity->flags[INVISIBLE] = true;
					}
					else
					{
						entity->sprite = itemModel(myStats->weapon);
						if ( itemCategory(myStats->weapon) == SPELLBOOK )
						{
							entity->flags[INVISIBLE] = true;
						}
						else
						{
							entity->flags[INVISIBLE] = false;
						}
					}
					if ( multiplayer == SERVER )
					{
						// update sprites for clients
						if ( entity->ticks >= *cvar_entity_bodypart_sync_tick )
						{
							bool updateBodypart = false;
							if ( entity->skill[10] != entity->sprite )
							{
								entity->skill[10] = entity->sprite;
								updateBodypart = true;
							}
							if ( entity->skill[11] != entity->flags[INVISIBLE] )
							{
								entity->skill[11] = entity->flags[INVISIBLE];
								updateBodypart = true;
							}
							if ( entity->getUID() % (TICKS_PER_SECOND * 10) == ticks % (TICKS_PER_SECOND * 10) )
							{
								updateBodypart = true;
							}
							if ( updateBodypart )
							{
								serverUpdateEntityBodypart(my, bodypart);
							}
						}
					}
				}
				else
				{
					if ( entity->sprite <= 0 )
					{
						entity->flags[INVISIBLE] = true;
					}
				}
				if ( weaponarm != nullptr )
				{
					my->handleHumanoidWeaponLimb(entity, weaponarm);
				}
				break;
			// shield
			case LIMB_HUMANOID_SHIELD:
				if ( multiplayer != CLIENT )
				{
					if ( myStats->shield == nullptr )
					{
						entity->flags[INVISIBLE] = true;
						entity->sprite = 0;
					}
					else
					{
						entity->flags[INVISIBLE] = false;
						entity->sprite = itemModel(myStats->shield);
						if ( itemTypeIsQuiver(myStats->shield->type) )
						{
							entity->handleQuiverThirdPersonModel(*myStats);
						}
					}
					if ( myStats->getEffectActive(EFF_INVISIBLE) || wearingring ) //TODO: isInvisible()?
					{
						entity->flags[INVISIBLE] = true;
					}
					if ( multiplayer == SERVER )
					{
						// update sprites for clients
						if ( entity->ticks >= *cvar_entity_bodypart_sync_tick )
						{
							bool updateBodypart = false;
							if ( entity->skill[10] != entity->sprite )
							{
								entity->skill[10] = entity->sprite;
								updateBodypart = true;
							}
							if ( entity->skill[11] != entity->flags[INVISIBLE] )
							{
								entity->skill[11] = entity->flags[INVISIBLE];
								updateBodypart = true;
							}
							if ( entity->getUID() % (TICKS_PER_SECOND * 10) == ticks % (TICKS_PER_SECOND * 10) )
							{
								updateBodypart = true;
							}
							if ( updateBodypart )
							{
								serverUpdateEntityBodypart(my, bodypart);
							}
						}
					}
				}
				else
				{
					if ( entity->sprite <= 0 )
					{
						entity->flags[INVISIBLE] = true;
					}
				}
				my->handleHumanoidShieldLimb(entity, shieldarm);
				break;
			// cloak
			case LIMB_HUMANOID_CLOAK:
				if ( multiplayer != CLIENT )
				{
					if ( myStats->cloak == nullptr || myStats->getEffectActive(EFF_INVISIBLE) || wearingring ) //TODO: isInvisible()?
					{
						entity->flags[INVISIBLE] = true;
					}
					else
					{
						entity->flags[INVISIBLE] = false;
						entity->sprite = itemModel(myStats->cloak);
					}
					if ( multiplayer == SERVER )
					{
						// update sprites for clients
						if ( entity->ticks >= *cvar_entity_bodypart_sync_tick )
						{
							bool updateBodypart = false;
							if ( entity->skill[10] != entity->sprite )
							{
								entity->skill[10] = entity->sprite;
								updateBodypart = true;
							}
							if ( entity->skill[11] != entity->flags[INVISIBLE] )
							{
								entity->skill[11] = entity->flags[INVISIBLE];
								updateBodypart = true;
							}
							if ( entity->getUID() % (TICKS_PER_SECOND * 10) == ticks % (TICKS_PER_SECOND * 10) )
							{
								updateBodypart = true;
							}
							if ( updateBodypart )
							{
								serverUpdateEntityBodypart(my, bodypart);
							}
						}
					}
				}
				else
				{
					if ( entity->sprite <= 0 )
					{
						entity->flags[INVISIBLE] = true;
					}
				}
				entity->x -= cos(my->yaw);
				entity->y -= sin(my->yaw);
				entity->yaw += PI / 2;
				break;
			// helm
			case LIMB_HUMANOID_HELMET:
				helmet = entity;
				entity->focalx = limbs[INSECTOID][9][0]; // 0
				entity->focaly = limbs[INSECTOID][9][1]; // 0
				entity->focalz = limbs[INSECTOID][9][2]; // -2
				entity->pitch = my->pitch;
				entity->roll = 0;
				if ( multiplayer != CLIENT )
				{
					entity->sprite = itemModel(myStats->helmet);
					if ( myStats->helmet == nullptr || myStats->getEffectActive(EFF_INVISIBLE) || wearingring ) //TODO: isInvisible()?
					{
						entity->flags[INVISIBLE] = true;
					}
					else
					{
						entity->flags[INVISIBLE] = false;
					}
					if ( multiplayer == SERVER )
					{
						// update sprites for clients
						if ( entity->ticks >= *cvar_entity_bodypart_sync_tick )
						{
							bool updateBodypart = false;
							if ( entity->skill[10] != entity->sprite )
							{
								entity->skill[10] = entity->sprite;
								updateBodypart = true;
							}
							if ( entity->skill[11] != entity->flags[INVISIBLE] )
							{
								entity->skill[11] = entity->flags[INVISIBLE];
								updateBodypart = true;
							}
							if ( entity->getUID() % (TICKS_PER_SECOND * 10) == ticks % (TICKS_PER_SECOND * 10) )
							{
								updateBodypart = true;
							}
							if ( updateBodypart )
							{
								serverUpdateEntityBodypart(my, bodypart);
							}
						}
					}
				}
				else
				{
					if ( entity->sprite <= 0 )
					{
						entity->flags[INVISIBLE] = true;
					}
				}
				my->setHelmetLimbOffset(entity);
				break;
			// mask
			case LIMB_HUMANOID_MASK:
				entity->focalx = limbs[INSECTOID][10][0]; // 0
				entity->focaly = limbs[INSECTOID][10][1]; // 0
				entity->focalz = limbs[INSECTOID][10][2]; // .25
				entity->pitch = my->pitch;
				entity->roll = PI / 2;
				if ( multiplayer != CLIENT )
				{
					if ( myStats->mask == nullptr || myStats->getEffectActive(EFF_INVISIBLE) || wearingring ) //TODO: isInvisible()?
					{
						entity->flags[INVISIBLE] = true;
					}
					else
					{
						entity->flags[INVISIBLE] = false;
					}
					if ( myStats->mask != nullptr )
					{
						if ( myStats->mask->type == TOOL_GLASSES )
						{
							entity->sprite = 165; // GlassesWorn.vox
						}
						else if ( myStats->mask->type == MONOCLE )
						{
							entity->sprite = 1196; // monocleWorn.vox
						}
						else
						{
							entity->sprite = itemModel(myStats->mask);
						}
					}
					if ( multiplayer == SERVER )
					{
						// update sprites for clients
						if ( entity->ticks >= *cvar_entity_bodypart_sync_tick )
						{
							bool updateBodypart = false;
							if ( entity->skill[10] != entity->sprite )
							{
								entity->skill[10] = entity->sprite;
								updateBodypart = true;
							}
							if ( entity->skill[11] != entity->flags[INVISIBLE] )
							{
								entity->skill[11] = entity->flags[INVISIBLE];
								updateBodypart = true;
							}
							if ( entity->getUID() % (TICKS_PER_SECOND * 10) == ticks % (TICKS_PER_SECOND * 10) )
							{
								updateBodypart = true;
							}
							if ( updateBodypart )
							{
								serverUpdateEntityBodypart(my, bodypart);
							}
						}
					}
				}
				else
				{
					if ( entity->sprite <= 0 )
					{
						entity->flags[INVISIBLE] = true;
					}
				}
				if ( entity->sprite != 165 && entity->sprite != 1196 )
				{
					if ( entity->sprite == items[MASK_SHAMAN].index )
					{
						entity->roll = 0;
						my->setHelmetLimbOffset(entity);
						my->setHelmetLimbOffsetWithMask(helmet, entity);
					}
					else if ( EquipmentModelOffsets.modelOffsetExists(INSECTOID, entity->sprite, my->sprite) )
					{
						my->setHelmetLimbOffset(entity);
						my->setHelmetLimbOffsetWithMask(helmet, entity);
					}
					else
					{
						entity->focalx = limbs[INSECTOID][10][0] + .35; // .35
						entity->focaly = limbs[INSECTOID][10][1] - 2; // -2
						entity->focalz = limbs[INSECTOID][10][2]; // .25
					}
				}
				else
				{
					entity->focalx = limbs[INSECTOID][10][0] + .25; // .25
					entity->focaly = limbs[INSECTOID][10][1] - 2.25; // -2.25
					entity->focalz = limbs[INSECTOID][10][2]; // .25
				}
				break;
			// Left wing:
			case INSECTOID_WING_LEFT:
			{
				additionalLimb = entity;
				entity->focalx = limbs[INSECTOID][11][0];
				entity->focaly = limbs[INSECTOID][11][1];
				entity->focalz = limbs[INSECTOID][11][2];
				entity->flags[INVISIBLE] = true;
				
				entity->flags[INVISIBLE] = my->flags[INVISIBLE];
				entity->sprite = getInsectoidBodySprite(my, bodypart);
				if ( torso && torso->sprite != 727 && torso->sprite != 761 
					&& torso->sprite != 458 && torso->sprite != 1060
					&& torso->sprite != 2695 && torso->sprite != 2705 )
				{
					// wearing armor, offset more.
					entity->x -= 2.25 * cos(my->yaw);
					entity->y -= 2.25 * sin(my->yaw);
				}
				else
				{
					entity->x -= 1.5 * cos(my->yaw);
					entity->y -= 1.5 * sin(my->yaw);
				}
				bool moving = false;
				if ( fabs(my->vel_x) > 0.1 || fabs(my->vel_y) > 0.1 || insectoidLevitating )
				{
					moving = true;
				}

				if ( entity->skill[0] == 0 )
				{
					if ( moving )
					{
						if ( insectoidLevitating )
						{
							entity->fskill[0] += std::min(std::max(0.2, dist * INSECTOIDWALKSPEED), 2.f * INSECTOIDWALKSPEED); // move proportional to move speed
						}
						else
						{
							entity->fskill[0] += std::min(dist * INSECTOIDWALKSPEED, 2.f * INSECTOIDWALKSPEED); // move proportional to move speed
						}
					}
					else if ( my->monsterAttack != 0 )
					{
						entity->fskill[0] += INSECTOIDWALKSPEED; // move fixed speed when attacking if stationary
					}
					else
					{
						entity->fskill[0] += 0.01; // otherwise move slow idle
					}

					if ( entity->fskill[0] > PI / 3 || ((!moving || my->monsterAttack != 0) && entity->fskill[0] > PI / 5) )
					{
						// switch direction if angle too great, angle is shorter if attacking or stationary
						entity->skill[0] = 1;
					}
				}
				else // reverse of the above
				{
					if ( moving )
					{
						if ( insectoidLevitating )
						{
							entity->fskill[0] -= std::min(std::max(0.15, dist * INSECTOIDWALKSPEED), 2.f * INSECTOIDWALKSPEED);
						}
						else
						{
							entity->fskill[0] -= std::min(dist * INSECTOIDWALKSPEED, 2.f * INSECTOIDWALKSPEED);
						}
					}
					else if ( my->monsterAttack != 0 )
					{
						entity->fskill[0] -= INSECTOIDWALKSPEED;
					}
					else
					{
						entity->fskill[0] -= 0.007;
					}

					if ( entity->fskill[0] < -PI / 32 )
					{
						entity->skill[0] = 0;
					}
				}
				entity->yaw += entity->fskill[0];
				break;
			}
			// Right wing:
			case INSECTOID_WING_RIGHT:
				entity->focalx = limbs[INSECTOID][12][0];
				entity->focaly = limbs[INSECTOID][12][1];
				entity->focalz = limbs[INSECTOID][12][2];
				entity->flags[INVISIBLE] = true;
				entity->flags[INVISIBLE] = my->flags[INVISIBLE];
				entity->sprite = entity->sprite = getInsectoidBodySprite(my, bodypart);
				if ( additionalLimb ) // follow the yaw of the previous limb.
				{
					entity->yaw -= additionalLimb->fskill[0];
				}
				if ( torso && torso->sprite != 727 && torso->sprite != 761 
					&& torso->sprite != 458 && torso->sprite != 1060
					&& torso->sprite != 2695 && torso->sprite != 2705 )
				{
					// wearing armor, offset more.
					entity->x -= 2.25 * cos(my->yaw);
					entity->y -= 2.25 * sin(my->yaw);
				}
				else
				{
					entity->x -= 1.5 * cos(my->yaw);
					entity->y -= 1.5 * sin(my->yaw);
				}
				break;
		}
	}
	// rotate shield a bit
	node_t* shieldNode = list_Node(&my->children, 8);
	if ( shieldNode )
	{
		Entity* shieldEntity = (Entity*)shieldNode->element;
		if ( shieldEntity->sprite != items[TOOL_TORCH].index && shieldEntity->sprite != items[TOOL_LANTERN].index && shieldEntity->sprite != items[TOOL_CRYSTALSHARD].index )
		{
			shieldEntity->yaw -= PI / 6;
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

void Entity::insectoidChooseWeapon(const Entity* target, double dist)
{
	if ( monsterSpecialState != 0 )
	{
		//Holding a weapon assigned from the special attack. Don't switch weapons.
		//messagePlayer()
		return;
	}

	Stat *myStats = getStats();
	if ( !myStats )
	{
		return;
	}

	/*if ( myStats->weapon && (itemCategory(myStats->weapon) == MAGICSTAFF || itemCategory(myStats->weapon) == SPELLBOOK) )
	{
		return;
	}*/

	int specialRoll = -1;
	int bonusFromHP = 0;

	// throwing weapons
	// occurs less often against fellow monsters.
	if ( monsterSpecialTimer == 0 && (ticks % 10 == 0) && monsterAttack == 0 )
	{
		specialRoll = local_rng.rand() % (20 + 40 * (target != nullptr && target->behavior == &actMonster));
		//messagePlayer(0, "rolled: %d", specialRoll);
		if ( myStats->HP <= myStats->MAXHP * 0.6 )
		{
			bonusFromHP += 1; // +5% chance if on low health
		}
		if ( myStats->HP <= myStats->MAXHP * 0.3 )
		{
			bonusFromHP += 1; // +extra 5% chance if on lower health
		}
		if ( specialRoll < (1 + bonusFromHP) ) // +5% base
		{
			node_t* thrownNode = itemNodeInInventory(myStats, -1, THROWN);
			if ( myStats->getAttribute("special_npc") == "kerri" )
			{
				if ( myStats->getAttributeInt("insectoid_summon") <= 0 )
				{
					int numFollowers = 0;
					for ( node_t* node = map.creatures->first; node; node = node->next )
					{
						if ( Entity* entity = (Entity*)node->element )
						{
							if ( entity->getStats() && entity->getStats()->leader_uid == getUID() )
							{
								++numFollowers;
							}
						}
					}

					if ( numFollowers < 3 )
					{
						int chance = std::max(1, numFollowers + 1);
						if ( local_rng.rand() % chance == 0 )
						{
							attack(MONSTER_POSE_SPECIAL_WINDUP1, 0, nullptr);
							monsterSpecialTimer = 3 * TICKS_PER_SECOND;
							myStats->setAttributeInt("insectoid_summon", 20 * TICKS_PER_SECOND);
							monsterHitTime = 0;
							return;
						}
					}
				}

				if ( (local_rng.rand() % 2 == 0 || !thrownNode) )
				{
					node_t* node = itemNodeInInventory(myStats, -1, SPELLBOOK);
					if ( node != nullptr )
					{
						bool swapped = swapMonsterWeaponWithInventoryItem(this, myStats, node, false, true);
						if ( swapped )
						{
							monsterSpecialState = INSECTOID_ACID;
							monsterHitTime = std::max(HITRATE, monsterHitTime);
						}
						return;
					}
				}
			}
			else if ( myStats->getAttribute("special_npc") == "xaz" )
			{
				if ( dist <= 64 || (dist <= 92 && local_rng.rand() % 2 == 0) )
				{
					node_t* node = itemNodeInInventory(myStats, -1, SPELLBOOK);
					if ( node != nullptr )
					{
						bool swapped = swapMonsterWeaponWithInventoryItem(this, myStats, node, false, true);
						if ( swapped )
						{
							monsterSpecialState = INSECTOID_ACID;
							monsterHitTime = std::max(HITRATE, monsterHitTime);
						}
						return;
					}
				}
			}
			else if ( dist <= 48 && (local_rng.rand() % 2 == 0 || !thrownNode) )
			{
				node_t* node = itemNodeInInventory(myStats, -1, SPELLBOOK);
				if ( node != nullptr )
				{
					bool swapped = swapMonsterWeaponWithInventoryItem(this, myStats, node, false, true);
					if ( swapped )
					{
						monsterSpecialState = INSECTOID_ACID;
						monsterHitTime = std::max(HITRATE, monsterHitTime);
					}
					return;
				}
			}

			if ( thrownNode != nullptr )
			{
				bool swapped = swapMonsterWeaponWithInventoryItem(this, myStats, thrownNode, true, true);
				if ( swapped )
				{
					if ( myStats->weapon->count > 1 )
					{
						if ( myStats->getAttribute("special_npc") == "xaz" )
						{
							monsterSpecialState = INSECTOID_DOUBLETHROW_FIRST;
						}
						else
						{
							monsterSpecialState = INSECTOID_DOUBLETHROW_FIRST + local_rng.rand() % 2; // 50% for double throw.
						}
					}
					else
					{
						monsterSpecialState = INSECTOID_DOUBLETHROW_SECOND;
					}
					monsterHitTime = std::max(HITRATE, monsterHitTime);
				}
				return;
			}
		}
	}

	bool inMeleeRange = monsterInMeleeRange(target, dist);

	if ( inMeleeRange )
	{
		//Switch to a melee weapon if not already wielding one. Unless monster special state is overriding the AI.
		if ( !myStats->weapon || !isMeleeWeapon(*myStats->weapon) )
		{
			node_t* weaponNode = getMeleeWeaponItemNodeInInventory(myStats);
			if ( !weaponNode )
			{
				return; //Resort to fists.
			}

			bool swapped = swapMonsterWeaponWithInventoryItem(this, myStats, weaponNode, false, false);
			if ( !swapped )
			{
				//Don't return so that monsters will at least equip ranged weapons in melee range if they don't have anything else.
			}
			else
			{
				return;
			}
		}
		else
		{
			return;
		}
	}

	//Switch to a thrown weapon or a ranged weapon.
	if ( !myStats->weapon || isMeleeWeapon(*myStats->weapon) )
	{
		node_t *weaponNode = getRangedWeaponItemNodeInInventory(myStats, true);
		if ( !weaponNode )
		{
			return; //Nothing available
		}
		bool swapped = swapMonsterWeaponWithInventoryItem(this, myStats, weaponNode, false, false);
		return;
	}
	return;
}
