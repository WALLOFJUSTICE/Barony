/*-------------------------------------------------------------------------------

BARONY
File: monster_shadow.cpp
Desc: implements all of the shadow monster's code

Copyright 2013-2016 (c) Turning Wheel LLC, all rights reserved.
See LICENSE for details.

-------------------------------------------------------------------------------*/

#include <string>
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
#include "interface/consolecommand.hpp"
#include "scores.hpp"
#include "mod_tools.hpp"

static ConsoleVariable<bool> cvar_spawnArtemisia("/spawn_artemisia", false);

void initShadow(Entity* my, Stat* myStats)
{
	node_t* node;
	my->monsterShadowDontChangeName = 0; //By default, it does.
	if ( myStats && strcmp(myStats->name, "") != 0 )
	{
		my->monsterShadowDontChangeName = 1; //User set a name.
	}

	my->flags[BURNABLE] = true;
	my->initMonster(481);
	my->z = -1;

	if ( multiplayer != CLIENT )
	{
		MONSTER_SPOTSND = 318;
		MONSTER_SPOTVAR = 2;
		MONSTER_IDLESND = 313;
		MONSTER_IDLEVAR = 3;
	}
	if ( multiplayer != CLIENT && !MONSTER_INIT )
	{
		auto& rng = my->entity_rng ? *my->entity_rng : local_rng;

		if ( myStats != nullptr )
		{
			const auto levelData = gameLevels.getCurrentMap(currentlevel, secretleveltype);
			if ( !strncmp(map.name, "Underworld", 10) 
				&& (levelData.id == "underworld1_1" || levelData.id == "underworld1_2")
				&& my->monsterStoreType == 0 )
			{
				my->monsterStoreType = 2;
			}
			if ( !myStats->leader_uid )
			{
				myStats->leader_uid = 0;
			}

			// apply random stat increases if set in stat_shared.cpp or editor
			setRandomMonsterStats(myStats, rng);

			// generate 6 items max, less if there are any forced items from boss variants
			int customItemsToGenerate = ITEM_CUSTOM_SLOT_LIMIT;

			const bool boss =
			    rng.rand() % 50 == 0 &&
			    !my->flags[USERFLAG2] &&
			    !myStats->MISC_FLAGS[STAT_FLAG_DISABLE_MINIBOSS];

			// boss variants
			if ( *cvar_spawnArtemisia || (my->monsterStoreType == 1 && !my->flags[USERFLAG2]) )
			{
				myStats->setAttribute("special_npc", "artemisia");
				strcpy(myStats->name, MonsterData_t::getSpecialNPCName(*myStats).c_str());
				my->sprite = MonsterData_t::getSpecialNPCBaseModel(*myStats);
				myStats->sex = FEMALE;
				my->monsterShadowDontChangeName = 1;
				myStats->weapon = newItem(ARTIFACT_BOW, WORN, 0, 1, rng.rand(), false, nullptr);

				ItemType type = static_cast<ItemType>(QUIVER_SILVER + rng.rand() % 7);
				int amount = 10 + rng.rand() % 11;
				newItem(type, SERVICABLE, 0, amount, ITEM_GENERATED_QUIVER_APPEARANCE, true, &myStats->inventory);

				type = static_cast<ItemType>(QUIVER_SILVER + rng.rand() % 7);
				amount = 10 + rng.rand() % 11;
				newItem(type, SERVICABLE, 0, amount, ITEM_GENERATED_QUIVER_APPEARANCE, true, &myStats->inventory);
			}
			else if ( (boss || (*cvar_summonBosses && conductGameChallenges[CONDUCT_CHEATS_ENABLED])) && myStats->leader_uid == 0 )
			{
				myStats->setAttribute("special_npc", "baratheon"); //Long live the king, who commands his grue army.
				strcpy(myStats->name, MonsterData_t::getSpecialNPCName(*myStats).c_str());
				my->sprite = MonsterData_t::getSpecialNPCBaseModel(*myStats);
				myStats->sex = MALE;
				myStats->HP = 400;
				myStats->MAXHP = myStats->HP;
				myStats->OLDHP = myStats->HP;
				my->monsterShadowDontChangeName = 1; //Special monsters don't change their name either.
				myStats->GOLD = 1000;
				myStats->RANDOM_GOLD = 500;
				myStats->LVL = 50; // >:U
				newItem(MASK_PHANTOM, static_cast<Status>(WORN + rng.rand() % 3), -2 + rng.rand() % 5, 1, rng.rand(), false, &myStats->inventory);
			}
			else if ( my->monsterStoreType == 2 )
			{
				myStats->HP = std::min(myStats->HP, 120);
				myStats->MAXHP = myStats->HP;
				myStats->OLDHP = myStats->HP;
			}

			// random effects
			myStats->setEffectActive(EFF_LEVITATING, 1);
			myStats->EFFECTS_TIMERS[EFF_LEVITATING] = 0;

			// generates equipment and weapons if available from editor
			createMonsterEquipment(myStats, rng);

			// create any custom inventory items from editor if available
			createCustomInventory(myStats, customItemsToGenerate, rng);

			// count if any custom inventory items from editor
			int customItems = countCustomItems(myStats); //max limit of 6 custom items per entity.

														 // count any inventory items set to default in edtior
			int defaultItems = countDefaultItems(myStats);

			my->setHardcoreStats(*myStats);

			// generate the default inventory items for the monster, provided the editor sprite allowed enough default slots
			switch ( defaultItems )
			{
				case 6:
				case 5:
				case 4:
				case 3:
				case 2:
				case 1:
					if ( rng.rand() % 20 == 0 )
					{
						newItem(MASK_SPOOKY, static_cast<Status>(WORN + rng.rand() % 3), -2 + rng.rand() % 5, 1, rng.rand(), false, &myStats->inventory);
					}
					break;
				default:
					break;
			}
		}
	}

	// torso
	const int torso_sprite = my->sprite == 1087 ? 1090 :
	    (my->sprite == 1095 ? 1098 : 482);
	Entity* entity = newEntity(torso_sprite, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->scalex = 1.01;
	entity->scaley = 1.01;
	entity->scalez = 1.01;
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[SHADOW][1][0]; // 0
	entity->focaly = limbs[SHADOW][1][1]; // 0
	entity->focalz = limbs[SHADOW][1][2]; // 0
	entity->behavior = &actShadowLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// right leg
	const int rleg_sprite = my->sprite == 1087 ? 1089 :
	    (my->sprite == 1095 ? 1097 : 436);
	entity = newEntity(rleg_sprite, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[SHADOW][2][0]; // 0
	entity->focaly = limbs[SHADOW][2][1]; // 0
	entity->focalz = limbs[SHADOW][2][2]; // 2
	entity->behavior = &actShadowLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// left leg
	const int lleg_sprite = my->sprite == 1087 ? 1088 :
	    (my->sprite == 1095 ? 1096 : 435);
	entity = newEntity(lleg_sprite, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[SHADOW][3][0]; // 0
	entity->focaly = limbs[SHADOW][3][1]; // 0
	entity->focalz = limbs[SHADOW][3][2]; // 2
	entity->behavior = &actShadowLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// right arm
	const int rarm_sprite = my->sprite == 1087 ? 1085 :
	    (my->sprite == 1095 ? 1093 : 433);
	entity = newEntity(rarm_sprite, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[SHADOW][4][0]; // 0
	entity->focaly = limbs[SHADOW][4][1]; // 0
	entity->focalz = limbs[SHADOW][4][2]; // 1.5
	entity->behavior = &actShadowLimb;
	entity->parent = my->getUID();
	node = list_AddNodeLast(&my->children);
	node->element = entity;
	node->deconstructor = &emptyDeconstructor;
	node->size = sizeof(Entity*);
	my->bodyparts.push_back(entity);

	// left arm
	const int larm_sprite = my->sprite == 1087 ? 1083 :
	    (my->sprite == 1095 ? 1091 : 431);
	entity = newEntity(larm_sprite, 1, map.entities, nullptr); //Limb entity.
	entity->sizex = 4;
	entity->sizey = 4;
	entity->skill[2] = my->getUID();
	entity->flags[PASSABLE] = true;
	entity->flags[NOUPDATE] = true;
	entity->flags[USERFLAG2] = my->flags[USERFLAG2];
	entity->focalx = limbs[SHADOW][5][0]; // 0
	entity->focaly = limbs[SHADOW][5][1]; // 0
	entity->focalz = limbs[SHADOW][5][2]; // 1.5
	entity->behavior = &actShadowLimb;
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
	entity->focalx = limbs[SHADOW][6][0]; // 1.5
	entity->focaly = limbs[SHADOW][6][1]; // 0
	entity->focalz = limbs[SHADOW][6][2]; // -.5
	entity->behavior = &actShadowLimb;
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
	entity->focalx = limbs[SHADOW][7][0]; // 2
	entity->focaly = limbs[SHADOW][7][1]; // 0
	entity->focalz = limbs[SHADOW][7][2]; // 0
	entity->behavior = &actShadowLimb;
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
	entity->focalx = limbs[SHADOW][8][0]; // 0
	entity->focaly = limbs[SHADOW][8][1]; // 0
	entity->focalz = limbs[SHADOW][8][2]; // 4
	entity->behavior = &actShadowLimb;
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
	entity->focalx = limbs[SHADOW][9][0]; // 0
	entity->focaly = limbs[SHADOW][9][1]; // 0
	entity->focalz = limbs[SHADOW][9][2]; // -2
	entity->behavior = &actShadowLimb;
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
	entity->focalx = limbs[SHADOW][10][0]; // 0
	entity->focaly = limbs[SHADOW][10][1]; // 0
	entity->focalz = limbs[SHADOW][10][2]; // .25
	entity->behavior = &actShadowLimb;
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

void actShadowLimb(Entity* my)
{
	my->actMonsterLimb(true);
}

void shadowDie(Entity* my)
{
	int c;
	for ( c = 0; c < 5; c++ )
	{
		Entity* gib = spawnGib(my);
		serverSpawnGibForClient(gib);
	}

	my->spawnBlood(681);

	playSoundEntity(my, 316 + local_rng.rand() % 2, 128);

	my->removeMonsterDeathNodes();

	list_RemoveNode(my->mynode);
	return;
}

#define SHADOWWALKSPEED .05

void shadowMoveBodyparts(Entity* my, Stat* myStats, double dist)
{
	bool debugModel = monsterDebugModels(my, &dist);

	node_t* node;
	Entity* entity = NULL, *entity2 = NULL;
	Entity* rightbody = NULL;
	Entity* weaponarm = NULL;
	int bodypart;
	bool wearingring = false;

	// set invisibility //TODO: isInvisible()?
	if ( multiplayer != CLIENT )
	{
		if ( myStats->ring != NULL )
			if ( myStats->ring->type == RING_INVISIBILITY )
			{
				wearingring = true;
			}
		if ( myStats->cloak != NULL )
			if ( myStats->cloak->type == CLOAK_INVISIBILITY )
			{
				wearingring = true;
			}
		if ( myStats->getEffectActive(EFF_INVISIBLE) || wearingring == true )
		{
			my->flags[INVISIBLE] = true;
			my->flags[BLOCKSIGHT] = false;
			bodypart = 0;
			for ( node = my->children.first; node != NULL; node = node->next )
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
			for ( node = my->children.first; node != NULL; node = node->next )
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

		if ( multiplayer != CLIENT )
		{
			if ( myStats->getEffectActive(EFF_LIFT) )
			{
				my->z = -1.2;
				my->monsterAnimationLimbOvershoot = ANIMATE_OVERSHOOT_NONE;
				my->creatureHandleLiftZ();
			}
			else
			{
				my->creatureHoverZ = 0.0;
				if ( my->monsterAnimationLimbOvershoot == ANIMATE_OVERSHOOT_NONE )
				{
					my->z = -1.2;
					my->monsterAnimationLimbOvershoot = ANIMATE_OVERSHOOT_TO_SETPOINT;
				}
				if ( dist < 0.1 )
				{
					// not moving, float.
					limbAnimateWithOvershoot(my, ANIMATE_Z, 0.005, -2, 0.005, -1.2, ANIMATE_DIR_NEGATIVE);
				}
			}
		}

		if ( enableDebugKeys && (svFlags & SV_FLAG_CHEATS) )
		{
			static ConsoleVariable<int> cvar_shadow_spell("/shadow_spell", 1);
			if ( keystatus[SDLK_g] )
			{
				keystatus[SDLK_g] = 0;
				CastSpellProps_t props;
				props.setToMonsterCast(my, *cvar_shadow_spell);
				castSpell(my->getUID(), getSpellFromID(*cvar_shadow_spell), true, false, false, &props);
			}
			if ( keystatus[SDLK_h] )
			{
				keystatus[SDLK_h] = 0;
				*cvar_shadow_spell += 1;
			}
		}

		if ( myStats->getAttribute("special_npc") == "the entity" )
		{
			int progress = std::min(gameStatistics[STATISTICS_BACKROOMS_KEYS], 6);
			if ( my->ticks == (100 - (15 * progress)) * TICKS_PER_SECOND )
			{
				if ( !uidToEntity(my->monsterTarget) && my->monsterSpecialTimer == 0 && my->monsterSpecialState == 0 )
				{
					//messagePlayer(0, "Shadow idle telepotty.");
					my->monsterSpecialState = SHADOW_TELEPORT_ONLY;
					my->monsterSpecialTimer = MONSTER_SPECIAL_COOLDOWN_SHADOW_PASIVE_TELEPORT;
					my->shadowTeleportToTarget(nullptr, 3); // teleport in closer range
					my->monsterState = MONSTER_STATE_WAIT;
				}
			}
			if ( (my->ticks % (TICKS_PER_SECOND * 30)) == 0 )
			{
				int chance = 7 - progress;
				if ( chance > 0 )
				{
					if ( local_rng.rand() % chance == 0 )
					{
						Player::PlayerMechanics_t::backroomsTimer = (2 + progress) * TICKS_PER_SECOND;
						if ( my->monsterState == MONSTER_STATE_WAIT )
						{
							my->monsterMoveTime = 0;
						}
						for ( int i = 1; i < MAXPLAYERS; ++i )
						{
							if ( !client_disconnected[i] )
							{
								strcpy((char*)net_packet->data, "BCKR");
								SDLNet_Write32(Player::PlayerMechanics_t::backroomsTimer, &net_packet->data[4]);
								net_packet->address.host = net_clients[i - 1].host;
								net_packet->address.port = net_clients[i - 1].port;
								net_packet->len = 8;
								sendPacketSafe(net_sock, -1, net_packet, i - 1);
							}
						}
					}
				}
			}
			if ( my->monsterSpecialState == 0 && my->monsterSpecialTimer == 0 )
			{
				if ( (my->ticks % (TICKS_PER_SECOND * 40)) == (TICKS_PER_SECOND * 15) )
				{
					int chance = 7 - progress;
					if ( chance > 0 )
					{
						if ( local_rng.rand() % chance == 0 )
						{
							std::vector<Entity*> targets;
							for ( int i = 0; i < MAXPLAYERS; ++i )
							{
								if ( players[i]->entity )
								{
									targets.push_back(players[i]->entity);
								}
							}

							if ( targets.size() )
							{
								CastSpellProps_t props;
								Entity* target = targets[local_rng.rand() % targets.size()];
								props.target_x = my->x;
								props.target_y = my->y;
								props.targetUID = target->getUID();
								castSpell(my->getUID(), getSpellFromID(SPELL_HOLOGRAM), true, false, false, &props);
							}
						}
					}
				}
			}
		}
	}

	if ( Player::PlayerMechanics_t::backroomsTimer > 0 )
	{
		--Player::PlayerMechanics_t::backroomsTimer;
	}

	//Shadow stares you down while he does his special ability windup, and any of his spellcasting animations.
	if ( my->monsterAttack == MONSTER_POSE_MAGIC_WINDUP3 )
	{
		//Always turn to face the target.
		Entity* target = uidToEntity(my->monsterTarget);
		if ( target )
		{
			my->lookAtEntity(*target);
			my->monsterRotate();
		}
	}

	Entity* shieldarm = nullptr;

	//Move bodyparts
	for ( bodypart = 0, node = my->children.first; node != nullptr; node = node->next, bodypart++ )
	{
		if ( bodypart < 2 )
		{
			// post-swing head animation. client doesn't need to adjust the entity pitch, server will handle.
			if ( multiplayer != CLIENT && bodypart == 1 )
			{
				// sleeping
				if ( myStats->getEffectActive(EFF_ASLEEP) )
				{
					//my->z = 2.5;
					my->pitch = PI / 4;
				}
				if ( my->monsterAttack != MONSTER_POSE_MAGIC_WINDUP3 )
				{
					if ( my->pitch >= 0 && my->pitch < PI )
					{
						limbAnimateToLimit(my, ANIMATE_PITCH, -0.1, 0, false, 0.0);
					}
					else
					{
						limbAnimateToLimit(my, ANIMATE_PITCH, 0.1, 0, false, 0.0);
					}
				}
			}
			continue;
		}
		entity = (Entity*)node->element;
		entity->x = my->x;
		entity->y = my->y;
		entity->z = my->z;

		if ( (MONSTER_ATTACK == MONSTER_POSE_MAGIC_WINDUP1 ) && bodypart == LIMB_HUMANOID_RIGHTARM )
		{
			// don't let the creatures's yaw move the casting arm
		}
		else
		{
			entity->yaw = my->yaw;
		}

		if ( bodypart == LIMB_HUMANOID_RIGHTLEG || bodypart == LIMB_HUMANOID_LEFTARM )
		{
			if ( bodypart == LIMB_HUMANOID_LEFTARM && 
				(my->monsterAttack == MONSTER_POSE_MAGIC_WINDUP3
					|| my->monsterAttack == MONSTER_POSE_SPECIAL_WINDUP1 
					|| my->monsterAttack == MONSTER_POSE_MAGIC_WINDUP1
					|| my->monsterAttack == MONSTER_POSE_MAGIC_WINDUP2
					|| (my->monsterAttack == MONSTER_POSE_MAGIC_CAST1)) )
			{
				// leftarm follows the right arm during special mimic attack
				// will not work when shield is visible
				// else animate normally.
				node_t* shieldNode = list_Node(&my->children, 8);
				if ( shieldNode )
				{
					Entity* shield = (Entity*)shieldNode->element;
					if ( shield->flags[INVISIBLE] )
					{
						Entity* weaponarm = nullptr;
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
				}
			}
			else
			{
				if ( bodypart == LIMB_HUMANOID_RIGHTLEG )
				{
					Entity* rightbody = nullptr;
					// set rightbody to left leg.
					node_t* rightbodyNode = list_Node(&my->children, LIMB_HUMANOID_LEFTLEG);
					if ( rightbodyNode )
					{
						rightbody = (Entity*)rightbodyNode->element;
					}
					else
					{
						return;
					}

					node_t* shieldNode = list_Node(&my->children, 8);
					if ( shieldNode )
					{
						Entity* shield = (Entity*)shieldNode->element;
						if ( dist > 0.1 && (bodypart != LIMB_HUMANOID_LEFTARM || shield->sprite == 0) )
						{
							// walking to destination
							if ( !rightbody->skill[0] )
							{
								entity->pitch -= dist * SHADOWWALKSPEED / 2.0;
								if ( entity->pitch < 0 )
								{
									entity->pitch = 0;
									if ( bodypart == LIMB_HUMANOID_RIGHTLEG )
									{
										entity->skill[0] = 1;
									}
								}
							}
							else
							{
								entity->pitch += dist * SHADOWWALKSPEED / 2.0;
								if ( entity->pitch > 3 * PI / 8.0 )
								{
									entity->pitch = 3 * PI / 8.0;
									if ( bodypart == LIMB_HUMANOID_RIGHTLEG )
									{
										entity->skill[0] = 0;
									}
								}
							}
						}
						else
						{
							// coming to a stop
							if ( entity->pitch < PI / 4 )
							{
								entity->pitch += 1 / fmax(dist * .1, 10.0);
								if ( entity->pitch > PI / 4 )
								{
									entity->pitch = PI / 4;
								}
							}
							else if ( entity->pitch > PI / 4 )
							{
								entity->pitch -= 1 / fmax(dist * .1, 10.0);
								if ( entity->pitch < PI / 4 )
								{
									entity->pitch = PI / 4;
								}
							}
						}
					}
				}
				else
				{
					my->humanoidAnimateWalk(entity, node, bodypart, SHADOWWALKSPEED, dist, 0.4);
				}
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
					Entity* rightbody = nullptr;
					// set rightbody to left leg.
					node_t* rightbodyNode = list_Node(&my->children, LIMB_HUMANOID_LEFTLEG);
					if ( rightbodyNode )
					{
						rightbody = (Entity*)rightbodyNode->element;
					}
					else
					{
						return;
					}
				
					if ( my->monsterAttack == MONSTER_POSE_MAGIC_WINDUP3 )
					{
						if ( my->monsterAttackTime == 0 )
						{
							// init rotations
							weaponarm->pitch = 0;
							my->monsterArmbended = 0;
							my->monsterWeaponYaw = 0;
							weaponarm->roll = 0;
							weaponarm->skill[1] = 0;
							//createParticleDot(my);
							createParticleFociSorcery(my, SPELL_FORCE_BOMBARDMENT, false);
							// play casting sound
							playSoundEntityLocal(my, 170, 64);
							// monster scream
							playSoundEntityLocal(my, MONSTER_SPOTSND, 128);
							if ( multiplayer != CLIENT )
							{
								// freeze in place.
								myStats->setEffectActive(EFF_PARALYZED, 1);
								myStats->EFFECTS_TIMERS[EFF_PARALYZED] = 100;
							}
						}

						limbAnimateToLimit(weaponarm, ANIMATE_PITCH, -0.25, 5 * PI / 4, false, 0.0);
						if ( multiplayer != CLIENT )
						{
							// move the head and weapon yaw
							limbAnimateToLimit(my, ANIMATE_PITCH, -0.1, 14 * PI / 8, true, 0.1);
							limbAnimateToLimit(my, ANIMATE_WEAPON_YAW, 0.25, 1 * PI / 8, false, 0.0);
						}

						if ( my->monsterAttackTime >= 3 * ANIMATE_DURATION_WINDUP / (monsterGlobalAnimationMultiplier / 10.0) )
						{
							if ( multiplayer != CLIENT )
							{
								// cast spell on target.
								Entity* target = uidToEntity(my->monsterTarget);
								if ( target )
								{
									Entity* spellEntity = createParticleSapCenter(my, target, SHADOW_SPELLCAST, 624, 624);
									if ( spellEntity )
									{
										playSoundEntity(target, 251, 128); // play sound on hit target.
									}
									my->attack(MONSTER_POSE_SPECIAL_WINDUP1, 0, nullptr);
									my->shadowTeleportToTarget(target, 7);
									my->setEffect(EFF_INVISIBLE, true, TICKS_PER_SECOND * 10, true);
								}
							}
						}
					}
					else if ( my->monsterAttack == MONSTER_POSE_SPECIAL_WINDUP1 )
					{
						if ( my->monsterAttackTime == 0 )
						{
							// init rotations
							weaponarm->skill[1] = 0;
						}

						if ( weaponarm->skill[1] == 0 && my->monsterAttackTime > 2 * ANIMATE_DURATION_WINDUP )
						{
							// swing and flare out arm.
							if ( limbAnimateToLimit(weaponarm, ANIMATE_PITCH, 0.25, 1 * PI / 4, false, 0.0) && limbAnimateToLimit(weaponarm, ANIMATE_ROLL, -0.1, 30 * PI / 16, false, 0.0) )
							{
								weaponarm->skill[1] = 1;
							}
						}
						else if ( weaponarm->skill[1] == 1 )
						{
							// return to neutral pitch.
							limbAnimateToLimit(weaponarm, ANIMATE_PITCH, -0.25, 0, false, 0.0);
						}
						if ( my->monsterAttackTime >= 4 * ANIMATE_DURATION_WINDUP / (monsterGlobalAnimationMultiplier / 10.0) )
						{
							weaponarm->skill[0] = rightbody->skill[0];
							weaponarm->pitch = rightbody->pitch;
							weaponarm->roll = 0;
							my->monsterWeaponYaw = 0;
							my->monsterArmbended = 0;
							my->monsterAttack = 0;
							Entity* leftarm = nullptr;
							node_t* leftarmNode = list_Node(&my->children, LIMB_HUMANOID_LEFTARM);
							if ( leftarmNode )
							{
								leftarm = (Entity*)leftarmNode->element;
								leftarm->roll = 0;
							}
						}
					}
					// vertical chop attack
					else if ( my->monsterAttack == MONSTER_POSE_MAGIC_CAST1 )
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
							if ( limbAnimateToLimit(weaponarm, ANIMATE_PITCH, -0.25, 7 * PI / 4, false, 0.0) )
							{
								weaponarm->skill[0] = rightbody->skill[0];
								my->monsterWeaponYaw = 0;
								weaponarm->pitch = rightbody->pitch;
								weaponarm->roll = 0;
								my->monsterArmbended = 0;
								my->monsterAttack = 0;
								Entity* leftarm = nullptr;
								// set leftbody to right leg.
								node_t* leftarmNode = list_Node(&my->children, LIMB_HUMANOID_RIGHTLEG);
								if ( leftarmNode )
								{
									leftarm = (Entity*)leftarmNode->element;
									leftarm->pitch = PI / 16;
									leftarm->roll = 0;
								}
								else
								{
									return;
								}
							}
						}
					}
					else
					{
						my->handleWeaponArmAttack(weaponarm);
					}
				}
			}
			else if ( bodypart == LIMB_HUMANOID_CLOAK )
			{
				entity->pitch = entity->fskill[0];
			}

			if ( bodypart == LIMB_HUMANOID_LEFTLEG )
			{
				if ( bodypart != LIMB_HUMANOID_RIGHTARM || (my->monsterAttack == 0 && my->monsterAttackTime == 0) )
				{
					if ( dist > 0.1 )
					{
						if ( entity->skill[0] )
						{
							entity->pitch -= dist * SHADOWWALKSPEED / 2.0;
							if ( entity->pitch < 0 )
							{
								entity->skill[0] = 0;
								entity->pitch = 0;
							}
						}
						else
						{
							entity->pitch += dist * SHADOWWALKSPEED / 2.0;
							if ( entity->pitch > 3 * PI / 8.0 )
							{
								entity->skill[0] = 1;
								entity->pitch = 3 * PI / 8.0;
							}
						}
					}
					else
					{
						if ( entity->pitch < PI / 4 )
						{
							entity->pitch += 1 / fmax(dist * .1, 10.0);
							if ( entity->pitch > PI / 4 )
							{
								entity->pitch = PI / 4;
							}
						}
						else if ( entity->pitch > PI / 4 )
						{
							entity->pitch -= 1 / fmax(dist * .1, 10.0);
							if ( entity->pitch < PI / 4 )
							{
								entity->pitch = PI / 4;
							}
						}
					}
				}
			}
			else
			{
				my->humanoidAnimateWalk(entity, node, bodypart, SHADOWWALKSPEED, dist, 0.4);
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
				if ( multiplayer != CLIENT )
				{
					if ( myStats->breastplate == NULL || !itemModel(myStats->breastplate, false, my) )
					{
						entity->sprite = my->sprite == 1087 ? 1090 :
						    (my->sprite == 1095 ? 1098 : 482);
					}
					else
					{
						entity->sprite = itemModel(myStats->breastplate, false, my);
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
				entity->x -= .25 * cos(my->yaw);
				entity->y -= .25 * sin(my->yaw);
				entity->z += 2;
				break;
			// right leg
			case LIMB_HUMANOID_RIGHTLEG:
				entity->sprite = my->sprite == 1087 ? 1089 :
				    (my->sprite == 1095 ? 1097 : 436);
				entity->x += 1 * cos(my->yaw + PI / 2) + .25 * cos(my->yaw);
				entity->y += 1 * sin(my->yaw + PI / 2) + .25 * sin(my->yaw);
				entity->z += 4;
				if ( my->z >= 2.4 && my->z <= 2.6 )
				{
					entity->yaw += PI / 8;
					entity->pitch = -PI / 2;
				}
				break;
			// left leg
			case LIMB_HUMANOID_LEFTLEG:
				entity->sprite = my->sprite == 1087 ? 1088 :
				    (my->sprite == 1095 ? 1096 : 435);
				entity->x -= 1 * cos(my->yaw + PI / 2) - .25 * cos(my->yaw);
				entity->y -= 1 * sin(my->yaw + PI / 2) - .25 * sin(my->yaw);
				entity->z += 4;
				if ( my->z >= 2.4 && my->z <= 2.6 )
				{
					entity->yaw -= PI / 8;
					entity->pitch = -PI / 2;
				}
				break;
			// right arm
			case LIMB_HUMANOID_RIGHTARM:
			{
				node_t* weaponNode = list_Node(&my->children, LIMB_HUMANOID_WEAPON);
				if ( weaponNode )
				{
					Entity* weapon = (Entity*)weaponNode->element;
					if ( MONSTER_ARMBENDED || (weapon->flags[INVISIBLE] && my->monsterState == MONSTER_STATE_WAIT) )
					{
						// if weapon invisible and I'm not attacking, relax arm.
						entity->focalx = limbs[SHADOW][4][0] - 0.25; // 0
						entity->focaly = limbs[SHADOW][4][1] - 0.25; // 0
						entity->focalz = limbs[SHADOW][4][2]; // 2
						entity->sprite = my->sprite == 1087 ? 1085 :
						    (my->sprite == 1095 ? 1093 : 433);
					}
					else
					{
						// else flex arm.
						entity->focalx = limbs[SHADOW][4][0];
						entity->focaly = limbs[SHADOW][4][1];
						entity->focalz = limbs[SHADOW][4][2];
						entity->sprite = my->sprite == 1087 ? 1086 :
						    (my->sprite == 1095 ? 1094 : 434);
					}
				}
				entity->x += 2.5 * cos(my->yaw + PI / 2) - .20 * cos(my->yaw);
				entity->y += 2.5 * sin(my->yaw + PI / 2) - .20 * sin(my->yaw);
				entity->z += .5;
				entity->yaw += MONSTER_WEAPONYAW;
				if ( my->z >= 2.4 && my->z <= 2.6 )
				{
					entity->pitch = 0;
				}
				break;
			}
			// left arm
			case LIMB_HUMANOID_LEFTARM:
			{
				shieldarm = entity;
				node_t* shieldNode = list_Node(&my->children, 8);
				if ( shieldNode )
				{
					Entity* shield = (Entity*)shieldNode->element;
					if ( shield->flags[INVISIBLE] && my->monsterState == MONSTER_STATE_WAIT )
					{
						// if weapon invisible and I'm not attacking, relax arm.
						entity->focalx = limbs[SHADOW][5][0] - 0.25; // 0
						entity->focaly = limbs[SHADOW][5][1] + 0.25; // 0
						entity->focalz = limbs[SHADOW][5][2]; // 2
						entity->sprite = my->sprite == 1087 ? 1083 :
						    (my->sprite == 1095 ? 1091 : 431);
					}
					else
					{
						// else flex arm.
						entity->focalx = limbs[SHADOW][5][0];
						entity->focaly = limbs[SHADOW][5][1];
						entity->focalz = limbs[SHADOW][5][2];
						entity->sprite = my->sprite == 1087 ? 1084 :
						    (my->sprite == 1095 ? 1092 : 432);
						if ( my->monsterAttack == MONSTER_POSE_MAGIC_WINDUP3 || my->monsterAttack == MONSTER_POSE_SPECIAL_WINDUP1 )
						{
							entity->yaw -= MONSTER_WEAPONYAW;
						}
						else if ( my->monsterAttack == MONSTER_POSE_MAGIC_WINDUP1 )
						{
							entity->yaw += (my->yaw - weaponarm->yaw);
						}
					}
				}
				entity->x -= 2.5 * cos(my->yaw + PI / 2) + .20 * cos(my->yaw);
				entity->y -= 2.5 * sin(my->yaw + PI / 2) + .20 * sin(my->yaw);
				entity->z += .5;
				if ( my->z >= 2.4 && my->z <= 2.6 )
				{
					entity->pitch = 0;
				}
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
					if ( myStats->weapon == NULL || myStats->getEffectActive(EFF_INVISIBLE) || wearingring ) //TODO: isInvisible()?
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
					if ( myStats->shield == NULL )
					{
						entity->flags[INVISIBLE] = true;
						entity->sprite = 0;
					}
					else
					{
						entity->flags[INVISIBLE] = false;
						entity->sprite = itemModel(myStats->shield);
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
				entity->x -= 2.5 * cos(my->yaw + PI / 2) + .20 * cos(my->yaw);
				entity->y -= 2.5 * sin(my->yaw + PI / 2) + .20 * sin(my->yaw);
				entity->z += 2.5;
				entity->yaw = shieldarm->yaw;
				entity->roll = 0;
				entity->pitch = 0;
				if ( entity->sprite == items[TOOL_LANTERN].index )
				{
				    entity->z += 2;
				}
	            if ( flickerLights || my->ticks % TICKS_PER_SECOND == 1 )
	            {
				    if ( entity->sprite == items[TOOL_TORCH].index )
				    {
					    entity2 = spawnFlame(entity, SPRITE_FLAME);
					    entity2->x += 2 * cos(entity->yaw);
					    entity2->y += 2 * sin(entity->yaw);
					    entity2->z -= 2;
				    }
				    else if ( entity->sprite == items[TOOL_CRYSTALSHARD].index )
				    {
					    /*entity2 = spawnFlame(entity, SPRITE_CRYSTALFLAME);
					    entity2->x += 2 * cos(entity->yaw);
					    entity2->y += 2 * sin(entity->yaw);
					    entity2->z -= 2;*/
				    }
				    else if ( entity->sprite == items[TOOL_LANTERN].index )
				    {
					    entity2 = spawnFlame(entity, SPRITE_FLAME);
					    entity2->x += 2 * cos(entity->yaw);
					    entity2->y += 2 * sin(entity->yaw);
					    entity2->z += 1;
				    }
				}
				if ( MONSTER_SHIELDYAW > PI / 32 )
				{
					if ( entity->sprite != items[TOOL_TORCH].index && entity->sprite != items[TOOL_LANTERN].index && entity->sprite != items[TOOL_CRYSTALSHARD].index )
					{
						// shield, so rotate a little.
						entity->roll += PI / 64;
					}
					else
					{
						entity->x += 0.25 * cos(my->yaw);
						entity->y += 0.25 * sin(my->yaw);
						entity->pitch += PI / 16;
						if ( entity2 )
						{
							entity2->x += 0.75 * cos(shieldarm->yaw);
							entity2->y += 0.75 * sin(shieldarm->yaw);
						}
					}
				}
				break;
			// cloak
			case LIMB_HUMANOID_CLOAK:
				if ( multiplayer != CLIENT )
				{
					if ( myStats->cloak == NULL || myStats->getEffectActive(EFF_INVISIBLE) || wearingring ) //TODO: isInvisible()?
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
				entity->focalx = limbs[SHADOW][9][0]; // 0
				entity->focaly = limbs[SHADOW][9][1]; // 0
				entity->focalz = limbs[SHADOW][9][2]; // -2
				entity->pitch = my->pitch;
				entity->roll = 0;
				if ( multiplayer != CLIENT )
				{
					entity->sprite = itemModel(myStats->helmet);
					if ( myStats->helmet == NULL || myStats->getEffectActive(EFF_INVISIBLE) || wearingring ) //TODO: isInvisible()?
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
				entity->focalx = limbs[SHADOW][10][0]; // 0
				entity->focaly = limbs[SHADOW][10][1]; // 0
				entity->focalz = limbs[SHADOW][10][2]; // .25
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
					if ( myStats->mask != NULL )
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
					entity->focalx = limbs[SHADOW][10][0] + .35; // .35
					entity->focaly = limbs[SHADOW][10][1] - 2; // -2
					entity->focalz = limbs[SHADOW][10][2]; // .25
				}
				else
				{
					entity->focalx = limbs[SHADOW][10][0] + .25; // .25
					entity->focaly = limbs[SHADOW][10][1] - 2.25; // -2.25
					entity->focalz = limbs[SHADOW][10][2]; // .25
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

bool Entity::shadowCanWieldItem(const Item& item) const
{
	Stat* myStats = getStats();
	if ( !myStats )
	{
		return false;
	}

	switch ( itemCategory(&item) )
	{
		case WEAPON:
			return true;
		case THROWN:
			return true;
		case ARMOR:
			if ( item.isShield() )
			{
				return true;
			}
			//if ( checkEquipType(&item) == TYPE_SHIELD )
			//{
			//	return true; //Can only wear shields, out of armor.
			//}
			return false;
		default:
			return false;
	}
}

struct ShadowSpell_t
{
	enum Type
	{
		DAMAGE,
		STATUS,
		BUFF
	};
	Type type = DAMAGE;
	int statusEffect = -1;
	bool shortrange = false;
};

static std::map<int, ShadowSpell_t> shadowSpells =
{
	{ SPELL_FORCEBOLT, {} },
	{ SPELL_MAGICMISSILE, {} },
	{ SPELL_COLD, {} },
	{ SPELL_FIREBALL, {} },
	{ SPELL_LIGHTNING, {} },
	{ SPELL_BLEED, {} },
	{ SPELL_ACID_SPRAY, {ShadowSpell_t::Type::DAMAGE, -1, true} },
	{ SPELL_POISON, {} },
	{ SPELL_SLIME_ACID , {ShadowSpell_t::Type::DAMAGE, -1, true} },
	{ SPELL_METEOR , {} },
	{ SPELL_ICE_WAVE , {} },
	{ SPELL_PSYCHIC_SPEAR , {} },
	{ SPELL_BLOOD_WAVES , {} },
	{ SPELL_LEAD_BOLT , {} },
	{ SPELL_MERCURY_BOLT , {} },
	{ SPELL_SPIRIT_WEAPON , {} },
	{ SPELL_SPORE_BOMB , {} },
	{ SPELL_LIGHTNING_BOLT , {} },
	{ SPELL_DISRUPT_EARTH , {} },
	{ SPELL_EARTH_SPINES , {} },
	{ SPELL_LIGHTNING_NEXUS , {} },
	{ SPELL_FIRE_WALL , {} },
	{ SPELL_METEOR_SHOWER , {} },
	{ SPELL_MYCELIUM_BOMB , {} },
	{ SPELL_BREATHE_FIRE , {ShadowSpell_t::Type::DAMAGE, -1, true} },
	{ SPELL_HOLY_BEAM , {} },
	{ SPELL_FROSTBALL , {} },
	{ SPELL_KEG_BOUNCE , {} },
	{ SPELL_ARC_LIGHTNING , {} },
	{ SPELL_FORCE_VOLLEY , {} },
	{ SPELL_FORCE_BOMBARDMENT , {} },
	{ SPELL_FIRE_TRAP_WALL , {} },
	{ SPELL_FIREBLAST , {} },
	{ SPELL_NOVA_FLAME , {} },
	{ SPELL_TOXIC_BOMB , {} },

	{ SPELL_SLEEP, {ShadowSpell_t::Type::STATUS, EFF_ASLEEP} },
	{ SPELL_CONFUSE, {ShadowSpell_t::Type::STATUS, EFF_CONFUSED} },
	{ SPELL_SLOW, {ShadowSpell_t::Type::STATUS, EFF_SLOW} },
	{ SPELL_STONEBLOOD, {ShadowSpell_t::Type::STATUS, EFF_PARALYZED, true} },
	{ SPELL_CHARM_MONSTER, {ShadowSpell_t::Type::STATUS, EFF_PACIFY} },
	{ SPELL_SPRAY_WEB, {ShadowSpell_t::Type::STATUS, EFF_WEBBED} },
	{ SPELL_WEAKNESS, {ShadowSpell_t::Type::STATUS, EFF_WEAKNESS} },
	{ SPELL_SHADOW_TAG, {ShadowSpell_t::Type::STATUS, EFF_SHADOW_TAGGED} },
	{ SPELL_TELEPULL, {ShadowSpell_t::Type::STATUS} },
	{ SPELL_MINIMISE , {ShadowSpell_t::Type::STATUS, EFF_MINIMISE} },
	{ SPELL_INCOHERENCE , {ShadowSpell_t::Type::STATUS, EFF_INCOHERENCE} },
	{ SPELL_DEFY_FLESH , {ShadowSpell_t::Type::STATUS, EFF_DEFY_FLESH} },
	{ SPELL_GREASE_SPRAY , {ShadowSpell_t::Type::STATUS, EFF_GREASY} },
	{ SPELL_COWARDICE , {ShadowSpell_t::Type::STATUS, EFF_COWARDICE} },
	{ SPELL_TELEKINESIS , {ShadowSpell_t::Type::STATUS} },
	{ SPELL_SPIN , {ShadowSpell_t::Type::STATUS} },
	{ SPELL_DIZZY , {ShadowSpell_t::Type::STATUS, EFF_DIZZY} },
	{ SPELL_CYCLONE , {ShadowSpell_t::Type::STATUS, EFF_LIFT} },
	{ SPELL_SLAM , {ShadowSpell_t::Type::STATUS, EFF_LIFT} },
	{ SPELL_IGNITE , {ShadowSpell_t::Type::STATUS} },
	{ SPELL_ICE_BLOCK , {ShadowSpell_t::Type::STATUS, EFF_FROST} },
	{ SPELL_ROOTS , {ShadowSpell_t::Type::STATUS, -1, true} },
	{ SPELL_PARALYZE_RAY , {ShadowSpell_t::Type::STATUS, EFF_PARALYZED} },
	{ SPELL_ENFEEBLE , {ShadowSpell_t::Type::STATUS, EFF_ENFEEBLE} },
	{ SPELL_FEEDBACK , {ShadowSpell_t::Type::STATUS, EFF_FEEDBACK} },
	{ SPELL_LETHARGY , {ShadowSpell_t::Type::STATUS, EFF_LETHARGY} },
	{ SPELL_STASIS , {ShadowSpell_t::Type::STATUS, EFF_STASIS} },
	{ SPELL_WEB_BOMB , {ShadowSpell_t::Type::STATUS, EFF_WEBBED} },
	{ SPELL_PUNISH , {ShadowSpell_t::Type::STATUS, EFF_PUNISHMENT} },
	{ SPELL_RUPTURE , {ShadowSpell_t::Type::STATUS, EFF_RUPTURE} },

	{ SPELL_HEALING, {ShadowSpell_t::Type::BUFF}},
	{ SPELL_EXTRAHEALING, {ShadowSpell_t::Type::BUFF}},
	{ SPELL_REFLECT_MAGIC, {ShadowSpell_t::Type::BUFF, EFF_MAGICREFLECT}},
	{ SPELL_VAMPIRIC_AURA, {ShadowSpell_t::Type::BUFF, EFF_VAMPIRICAURA} },
	{ SPELL_SPEED, {ShadowSpell_t::Type::BUFF, EFF_FAST}},
	{ SPELL_DASH , {ShadowSpell_t::Type::BUFF} },
	{ SPELL_GUARD_BODY , {ShadowSpell_t::Type::BUFF, EFF_GUARD_BODY} },
	{ SPELL_GUARD_SPIRIT , {ShadowSpell_t::Type::BUFF, EFF_GUARD_SPIRIT} },
	{ SPELL_DIVINE_GUARD , {ShadowSpell_t::Type::BUFF, EFF_DIVINE_GUARD} },
	{ SPELL_PROF_NIMBLENESS , {ShadowSpell_t::Type::BUFF, EFF_NIMBLENESS} },
	{ SPELL_PROF_GREATER_MIGHT , {ShadowSpell_t::Type::BUFF, EFF_GREATER_MIGHT} },
	{ SPELL_PROF_COUNSEL , {ShadowSpell_t::Type::BUFF, EFF_COUNSEL} },
	{ SPELL_PROF_STURDINESS , {ShadowSpell_t::Type::BUFF, EFF_STURDINESS} },
	{ SPELL_DIVINE_ZEAL , {ShadowSpell_t::Type::BUFF, EFF_DIVINE_ZEAL} },
	{ SPELL_MAXIMISE , {ShadowSpell_t::Type::BUFF, EFF_MAXIMISE} },
	{ SPELL_ENVENOM_WEAPON , {ShadowSpell_t::Type::BUFF, EFF_ENVENOM_WEAPON} },
	{ SPELL_SPORES , {ShadowSpell_t::Type::BUFF, EFF_SPORES, true} },
	{ SPELL_MIST_FORM , {ShadowSpell_t::Type::BUFF, EFF_MIST_FORM} },
	{ SPELL_FLAME_CLOAK , {ShadowSpell_t::Type::BUFF, EFF_FLAME_CLOAK} },
	{ SPELL_FLAME_SHIELD , {ShadowSpell_t::Type::BUFF, EFF_FLAME_SHIELD} },
	{ SPELL_THORNS , {ShadowSpell_t::Type::BUFF, EFF_THORNS} },
	{ SPELL_BLADEVINES , {ShadowSpell_t::Type::BUFF, EFF_THORNS} },
	{ SPELL_MAGICIANS_ARMOR , {ShadowSpell_t::Type::BUFF, EFF_MAGICIANS_ARMOR} },
	{ SPELL_SIGIL , {ShadowSpell_t::Type::BUFF, EFF_SIGIL} },
	{ SPELL_SANCTUARY , {ShadowSpell_t::Type::BUFF, EFF_SANCTUARY} },
	{ SPELL_SACRED_GROUND, {ShadowSpell_t::Type::BUFF, EFF_SANCTUARY} },
	{ SPELL_BLITZ_CHARGE , {ShadowSpell_t::Type::BUFF} },
	{ SPELL_BUFFET , {ShadowSpell_t::Type::BUFF, EFF_FLUTTER} },
	{ SPELL_GREATER_SIGIL , {ShadowSpell_t::Type::BUFF, EFF_SIGIL} },
	{ SPELL_TOXIC_ATTACKS , {ShadowSpell_t::Type::BUFF, EFF_TOXIC_WEAPON} },
	{ SPELL_PROF_ESPIONAGE , {ShadowSpell_t::Type::BUFF, EFF_NIMBLENESS} },
	{ SPELL_PROF_BRUTE_SQUAD , {ShadowSpell_t::Type::BUFF, EFF_GREATER_MIGHT} },
	{ SPELL_PROF_HIGH_COUNCIL , {ShadowSpell_t::Type::BUFF, EFF_COUNSEL} },
	{ SPELL_PROF_FRONT_LINE , {ShadowSpell_t::Type::BUFF, EFF_STURDINESS} },
	{ SPELL_DUST_STORM , {ShadowSpell_t::Type::BUFF, -1, true} },
};

void Entity::shadowDoSpellCast()
{
	Stat* myStats = getStats();
	if ( !myStats ) { return; }

	int cycle = myStats->getAttributeInt("shadow_spell_cycle");

	ShadowSpell_t::Type preferredSpellType = ShadowSpell_t::Type::DAMAGE;
	if ( cycle == 0 ) 
	{ 
		preferredSpellType = ShadowSpell_t::Type::DAMAGE;
	}
	else if ( cycle == 1 )
	{
		preferredSpellType = ShadowSpell_t::Type::STATUS;
	}
	else if ( cycle == 2 )
	{
		preferredSpellType = ShadowSpell_t::Type::BUFF;
	}

	Entity* target = uidToEntity(this->monsterTarget);
	Stat* targetStats = nullptr;
	bool shortrange = false;
	if ( target )
	{
		targetStats = target->getStats();
		real_t dist = entityDist(this, target);
		shortrange = dist < 40.0;
	}
	else
	{
		preferredSpellType = ShadowSpell_t::Type::BUFF;
	}

	std::set<int> spellsLearnedSet;
	for ( int i = 0; i < (NUM_SPELLS / 32); ++i )
	{
		std::string str = "shadow_spells_";
		str += std::to_string(i);
		if ( myStats->getAttribute(str) != "" )
		{
			Uint32 bits = std::stoul(myStats->getAttribute(str));
			for ( int j = 0; j < 32; ++j )
			{
				if ( bits & (1 << j) )
				{
					int spellID = i * 32 + j;
					if ( spellID != SPELL_NONE )
					{
						spellsLearnedSet.insert(spellID);
					}
				}
			}
		}
	}

	std::vector<unsigned int> spell_chances(NUM_SPELLS, 0);
	int num_chances = 0;
	for ( auto spellID : spellsLearnedSet )
	{
		if ( spellID > 0 && spellID < NUM_SPELLS )
		{
			auto find = shadowSpells.find(spellID);
			if ( find != shadowSpells.end() )
			{
				auto& details = find->second;
				if ( auto spell = getSpellFromID(spellID) )
				{
					if ( details.type == ShadowSpell_t::Type::BUFF )
					{
						if ( details.statusEffect >= 0 && myStats->getEffectActive(details.statusEffect) )
						{
							// skip if self buffed
							continue;
						}
					}
					if ( details.type == ShadowSpell_t::Type::STATUS )
					{
						if ( details.statusEffect >= 0 
							&& (!targetStats || (targetStats && targetStats->getEffectActive(details.statusEffect))) )
						{
							// skip if enemy afflicted
							continue;
						}
					}
					if ( spell->rangefinder == SpellRangefinderType::RANGEFINDER_TOUCH
						|| spell->rangefinder == SpellRangefinderType::RANGEFINDER_TOUCH_INTERACT )
					{
						if ( !target || (target && !target->monsterIsTargetable()) )
						{
							// no target
							continue;
						}
					}

					if ( details.type == preferredSpellType )
					{
						spell_chances[spellID] = 15;
						if ( details.shortrange && !shortrange )
						{
							spell_chances[spellID] = 1;
						}
						++num_chances;
					}
					else
					{
						spell_chances[spellID] = 1;
						++num_chances;
					}
				}
			}
		}
	}

	int tries = 10;
	CastSpellProps_t props;
	while ( num_chances && tries )
	{
		--tries;
		--num_chances;
		int spellID = local_rng.discrete(spell_chances.data(), spell_chances.size());
		spell_chances[spellID] = 0;
		bool result = props.setToMonsterCast(this, spellID);
		if ( result )
		{
			auto find = shadowSpells.find(spellID);
			if ( find != shadowSpells.end() )
			{
				if ( find->second.type == ShadowSpell_t::Type::DAMAGE )
				{
					cycle = 1;
				}
				else if ( find->second.type == ShadowSpell_t::Type::STATUS )
				{
					cycle = 2;
				}
				else
				{
					cycle = 0;
				}
				myStats->setAttributeInt("shadow_spell_cycle", cycle);
			}
			castSpell(uid, getSpellFromID(spellID), true, false, false, &props);
			return;
		}
		props = CastSpellProps_t();
	}

	castSpell(uid, getSpellFromID(SPELL_MAGICMISSILE), true, false);
}

void Entity::shadowSpecialAbility(bool initialMimic)
{
	//1. Turn invisible.
	//2. Mimic target's weapon & shield (only on initial cast).
	//3. Random chance to mimic other things.
	//4. Teleport to target.

	Stat *myStats = getStats();
	if ( !myStats )
	{
		return;
	}

	Entity *target = uidToEntity(monsterTarget);
	if ( !target )
	{
		//messagePlayer(clientnum, "Shadow's target deaded!");
		monsterReleaseAttackTarget();
		return;
	}

	Stat* targetStats = target->getStats();
	if ( !targetStats )
	{
		monsterReleaseAttackTarget(true); //Force get rid of the target since it has no stats -- it's useless to us!
		return;
	}

	//1. Turn invisible.
	//myStats->setEffectActive(EFF_INVISIBLE, 1);
	//myStats->EFFECTS_TIMERS[EFF_INVISIBLE] = 0; //Does not deactivate until it attacks.
	//messagePlayer(clientnum, "Turned invisible!");

	int numSpellsToMimic = 2;
	int numSkillsToMimic = 3;

	//2. Copy target's weapon & shield on initial activation of this ability only.
	if ( initialMimic )
	{
		if ( !monsterShadowDontChangeName )
		{
			std::string newName = "Shadow of ";
			if ( strcmp(targetStats->name, "") != 0 )
			{
				newName += targetStats->name;
			}
			else
			{
				newName += monstertypename[targetStats->type];
			}
			strcpy(myStats->name, newName.c_str());
		}

		monsterShadowInitialMimic = 0;
		//messagePlayer(clientnum, "[DEBUG: Entity::shadowSpecialAbility() ] Initial mimic.");
		//TODO: On initial mimic, need to reset some the tracking info on what's already been mimic'ed.
		//Such as dropping already equipped items.
		bool shadowAlreadyStartedWithWeapon = (myStats->weapon != nullptr);
		if ( !shadowAlreadyStartedWithWeapon )
		{
			if ( itemCategory(myStats->weapon) == SPELLBOOK )
			{
				//Don't want to drop spellbooks, though. Then the shadow would lose the spell.
				addItemToMonsterInventory(myStats->weapon);
				myStats->weapon = nullptr;
			}
			else
			{
				dropItemMonster(myStats->weapon, this, myStats);
			}
		}
		dropItemMonster(myStats->shield, this, myStats);

		//Skills do not get reset.
		//Attributes do not get reset.
		//Spells do not get reset.

		//On initial mimic, copy best melee weapon and shield from target's hands or inventory.
		Item *bestMeleeWeapon = target->getBestMeleeWeaponIHave();
		Item *bestShield = target->getBestShieldIHave();

		if ( target->behavior == &actPlayer && !players[target->skill[2]]->isLocalPlayer() )
		{
			int player = target->skill[2];
			if ( players[player]->mechanics.clientBestShadowTargets.first.count > 0 )
			{
				Item* tmpWeap = &players[player]->mechanics.clientBestShadowTargets.first;
				if ( isMeleeWeapon(*tmpWeap) && Item::isThisABetterWeapon(*tmpWeap, bestMeleeWeapon, *stats[player]) )
				{
					bestMeleeWeapon = &players[player]->mechanics.clientBestShadowTargets.first;
				}
			}
		}

		if ( bestMeleeWeapon && !shadowAlreadyStartedWithWeapon )
		{
			Item* wieldedCopy = new Item();
			copyItem(wieldedCopy, bestMeleeWeapon);
			wieldedCopy->appearance = MONSTER_ITEM_UNDROPPABLE_APPEARANCE;
			wieldedCopy->isDroppable = false;
			monsterEquipItem(*wieldedCopy, &myStats->weapon);
		}

		if ( target->behavior == &actPlayer && !players[target->skill[2]]->isLocalPlayer() )
		{
			int player = target->skill[2];
			if ( players[player]->mechanics.clientBestShadowTargets.second.count > 0 )
			{
				Item* tmpShield = &players[player]->mechanics.clientBestShadowTargets.second;
				if ( tmpShield->isShield() && Item::isThisABetterArmor(*tmpShield, bestShield, *stats[player]) )
				{
					bestShield = &players[player]->mechanics.clientBestShadowTargets.second;
				}
			}
		}

		if ( bestShield )
		{
			Item* wieldedCopy = new Item();
			copyItem(wieldedCopy, bestShield);
			wieldedCopy->appearance = MONSTER_ITEM_UNDROPPABLE_APPEARANCE;
			wieldedCopy->isDroppable = false;
			monsterEquipItem(*wieldedCopy, &myStats->shield);
		}

		//On initial mimic, copy more spells & skills.
		numSkillsToMimic += local_rng.rand()%3 + 1;
		numSpellsToMimic += local_rng.rand()%3 + 1;

		if ( target->behavior == actPlayer )
		{
			messagePlayer(target->skill[2], MESSAGE_HINT, Language::get(2516));
		}
	}
	else
	{
		if ( target->behavior == actPlayer )
		{
			messagePlayer(target->skill[2], MESSAGE_HINT, Language::get(2517));
		}
	}

	if ( myStats->getAttribute("special_npc") == "baratheon" )
	{
		{
			Sint32 targetSTR = statGetSTR(targetStats, target);
			Sint32 mySTR = myStats->STR;
			if ( targetSTR > mySTR )
			{
				int diff = targetSTR - mySTR;
				myStats->STR += diff / 2;
			}
		}

		{
			Sint32 targetDEX = statGetDEX(targetStats, target);
			Sint32 myDEX = myStats->DEX;
			if ( targetDEX > myDEX )
			{
				int diff = targetDEX - myDEX;
				myStats->DEX += diff / 2;
			}
		}

		{
			Sint32 targetINT = statGetINT(targetStats, target);
			Sint32 myINT = myStats->INT;
			if ( targetINT > myINT )
			{
				int diff = targetINT - myINT;
				myStats->INT += diff / 2;
			}
		}

		{
			Sint32 targetCON = statGetCON(targetStats, target);
			Sint32 myCON = myStats->CON;
			if ( targetCON > myCON )
			{
				int diff = targetCON - myCON;
				myStats->CON += diff / 2;
			}
		}
	}
	else
	{
		{
			Sint32 targetSTR = statGetSTR(targetStats, target);
			Sint32 mySTR = myStats->STR;
			if ( targetSTR > mySTR )
			{
				int diff = targetSTR - mySTR;
				myStats->STR += diff / 5;
			}
		}

		{
			Sint32 targetDEX = statGetDEX(targetStats, target);
			Sint32 myDEX = myStats->DEX;
			if ( targetDEX > myDEX )
			{
				int diff = targetDEX - myDEX;
				myStats->DEX += diff / 5;
			}
		}

		{
			Sint32 targetINT = statGetINT(targetStats, target);
			Sint32 myINT = myStats->INT;
			if ( targetINT > myINT )
			{
				int diff = targetINT - myINT;
				myStats->INT += diff / 5;
			}
		}
	}

	//3. Random chance to mimic other things.
	//Mimic target's skills (proficiencies).
	//First, get proficiencies to mimic:
	std::vector<int> skillsCanMimic;
	for ( int i = 0; i < NUMPROFICIENCIES; ++i )
	{
		if ( targetStats->getModifiedProficiency(i) > myStats->getProficiency(i) )
		{
			//Target is better, can mimic this proficiency.
			skillsCanMimic.push_back(i);
		}
	}
	//Now choose a random skill and copy it over.
	for ( int skillsMimicked = 0; skillsCanMimic.size() && skillsMimicked < numSkillsToMimic; ++skillsMimicked )
	{
		int choosen = local_rng.rand()%skillsCanMimic.size();
		myStats->setProficiency(skillsCanMimic[choosen], targetStats->getModifiedProficiency(skillsCanMimic[choosen]));

		//messagePlayer(clientnum, "DEBUG: Shadow mimicked skill %d.", skillsCanMimic[choosen]);
		skillsCanMimic.erase(skillsCanMimic.begin() + choosen); //No longer an eligible skill.
	}

	//Mimick spells.
	//First, search the target's inventory for spells the shadow likes.
	//For a player, it searches for the spell item.
	//For a monster, it searches for spellbooks (since monsters don't learn spells the normal way.
	std::vector<int> spellsCanMimic; //Array of spell IDs.
	std::set<int> spellsProcessedSet;
	std::set<int> spellsLearnedSet;
	for ( int i = 0; i < (NUM_SPELLS / 32); ++i )
	{
		std::string str = "shadow_spells_";
		str += std::to_string(i);
		if ( myStats->getAttribute(str) != "" )
		{
			Uint32 bits = std::stoul(myStats->getAttribute(str));
			for ( int j = 0; j < 32; ++j )
			{
				if ( bits & (1 << j) )
				{
					int spellID = i * 32 + j;
					if ( spellID != SPELL_NONE )
					{
						spellsLearnedSet.insert(spellID);
					}
				}
			}
		}
	}

	if ( target->behavior == actMonster && itemCategory(targetStats->weapon) == SPELLBOOK )
	{
		int spellID = getSpellIDFromSpellbook(targetStats->weapon->type);
		if ( spellID != SPELL_NONE && shadowCanMimickSpell(spellID) )
		{
			if ( spellsProcessedSet.find(spellID) == spellsProcessedSet.end() 
				&& spellsLearnedSet.find(spellID) == spellsLearnedSet.end() )
			{
				spellsCanMimic.push_back(spellID);
				spellsProcessedSet.insert(spellID);
			}
		}
	}

	if ( target->behavior == &actPlayer && !players[target->skill[2]]->isLocalPlayer() )
	{
		for ( auto spellID : players[target->skill[2]]->mechanics.clientLearnedSpells )
		{
			if ( spellID != SPELL_NONE && shadowCanMimickSpell(spellID) )
			{
				if ( spellsProcessedSet.find(spellID) == spellsProcessedSet.end()
					&& spellsLearnedSet.find(spellID) == spellsLearnedSet.end() )
				{
					spellsCanMimic.push_back(spellID);
					spellsProcessedSet.insert(spellID);
				}
			}
		}
	}

	for ( node_t* node = targetStats->inventory.first; node; node = node->next)
	{
		Item* item = static_cast<Item*>(node->element);
		if ( !item )
		{
			continue;
		}

		if ( target->behavior == actPlayer )
		{
			//Search player's inventory for the special spell item.
			if ( itemCategory(item) != SPELL_CAT )
			{
				continue;
			}

			spell_t *spell = getSpellFromItem(target->skill[2], item, false); //Do not free or delete this.
			if ( !spell )
			{
				continue;
			}

			/*int spellbookType = getSpellbookFromSpellID(spell->ID);
			if ( spellbookType == WOODEN_SHIELD )
			{
				continue;
			}
			Item* spellbook = newItem(static_cast<ItemType>(spellbookType), static_cast<Status>(DECREPIT), 0, 1, local_rng.rand(), true, nullptr);
			if ( !spellbook )
			{
				continue;
			}*/

			if ( shadowCanMimickSpell(spell->ID) )
			{
				if ( spellsProcessedSet.find(spell->ID) == spellsProcessedSet.end()
					&& spellsLearnedSet.find(spell->ID) == spellsLearnedSet.end() )
				{
					spellsCanMimic.push_back(spell->ID);
					spellsProcessedSet.insert(spell->ID);
				}
			}

			//free(spellbook);
		}
		else
		{
			//Search monster's inventory for spellbooks.
			if ( itemCategory(item) != SPELLBOOK )
			{
				continue;
			}

			spell_t *spell = getSpellFromID(getSpellIDFromSpellbook(item->type));

			if ( shadowCanMimickSpell(spell->ID) )
			{
				if ( spellsProcessedSet.find(spell->ID) == spellsProcessedSet.end()
					&& spellsLearnedSet.find(spell->ID) == spellsLearnedSet.end() )
				{
					spellsCanMimic.push_back(spell->ID);
					spellsProcessedSet.insert(spell->ID);
				}
			}
		}
	}

	//Now randomly choose & copy over a spell.
	int mimicSpellCycle = myStats->getAttributeInt("shadow_spell_mimic_cycle");
	for ( int spellsMimicked = 0; spellsMimicked < numSpellsToMimic; ++spellsMimicked )
	{
		if ( spellsCanMimic.size() )
		{
			std::vector<unsigned int> chances(spellsCanMimic.size(), 0);
			int index = -1;
			bool anychances = false;
			for ( auto spellID : spellsCanMimic )
			{
				++index;
				if ( spellsLearnedSet.find(spellID) != spellsLearnedSet.end() )
				{
					continue;
				}

				auto find = shadowSpells.find(spellID);
				if ( find != shadowSpells.end() )
				{
					if ( mimicSpellCycle == 0 && find->second.type == ShadowSpell_t::Type::DAMAGE )
					{
						chances[index] = 10;
					}
					else if ( mimicSpellCycle == 1 && find->second.type == ShadowSpell_t::Type::STATUS )
					{
						chances[index] = 10;
					}
					else if ( mimicSpellCycle == 2 && find->second.type == ShadowSpell_t::Type::BUFF )
					{
						chances[index] = 10;
					}
					else
					{
						chances[index] = 1;
					}
					anychances = true;
				}
			}
			if ( anychances )
			{
				int pick = local_rng.discrete(chances.data(), chances.size());
				int spellID = spellsCanMimic[pick];
				spellsLearnedSet.insert(spellID);
				++mimicSpellCycle;
				if ( mimicSpellCycle > 2 )
				{
					mimicSpellCycle = 0;
				}
			}
		}
	}

	myStats->setAttributeInt("shadow_spell_mimic_cycle", mimicSpellCycle);
	for ( int i = 0; i < (NUM_SPELLS / 32); ++i )
	{
		std::string str = "shadow_spells_";
		str += std::to_string(i);
		Uint32 bits = 0;
		for ( int j = 0; j < 32; ++j )
		{
			int spellID = i * 32 + j;
			if ( spellID != SPELL_NONE )
			{
				if ( spellsLearnedSet.find(spellID) != spellsLearnedSet.end() )
				{
					bits |= (1 << j);
				}
			}
		}
		myStats->setAttribute(str, std::to_string(bits));
	}

	if ( spellsLearnedSet.size() )
	{
		if ( !monsterHasSpellbook(SPELLBOOK_FORCEBOLT) )
		{
			if ( Item* item = newItem(SPELLBOOK_FORCEBOLT, DECREPIT, 0, 1, MONSTER_ITEM_UNDROPPABLE_APPEARANCE, true, &myStats->inventory) )
			{
				item->isDroppable = false;
			}
		}
	}

	//for ( int spellsMimicked = 0; spellsCanMimic.size() && spellsMimicked < numSkillsToMimic; ++spellsMimicked )
	//{
	//	int choosen = local_rng.rand()%spellsCanMimic.size();

	//	int spellbookType = getSpellbookFromSpellID(spellsCanMimic[choosen]);
	//	if ( spellbookType == WOODEN_SHIELD )
	//	{
	//		continue;
	//	}
	//	Item* spellbook = newItem(static_cast<ItemType>(spellbookType), static_cast<Status>(DECREPIT), 0, 1, local_rng.rand(), true, nullptr);
	//	if ( !spellbook )
	//	{
	//		continue;
	//	}

	//	if ( spellbook )
	//	{
	//		spellbook->appearance = MONSTER_ITEM_UNDROPPABLE_APPEARANCE;
	//		addItemToMonsterInventory(spellbook);

	//		//TODO: Delete debug.
	//		//spell_t* spell = getSpellFromID(getSpellIDFromSpellbook(spellbook->type));
	//		//messagePlayer(clientnum, "DEBUG: Shadow mimicked spell %s.", spell->getSpellName());
	//	}

	//	spellsCanMimic.erase(spellsCanMimic.begin() + choosen); //No longer an eligible spell.
	//}

	//shadowTeleportToTarget(target);
}

bool Entity::shadowCanMimickSpell(int spellID)
{
	if ( shadowSpells.find(spellID) != shadowSpells.end() )
	{
		return true;
	}
	return false;
}

void Entity::shadowTeleportToTarget(const Entity* target, int range)
{
	Entity* spellTimer = createParticleTimer(this, 60, 625);
	spellTimer->particleTimerPreDelay = 20; // wait 20 ticks before animation.
	spellTimer->particleTimerEndAction = PARTICLE_EFFECT_SHADOW_TELEPORT; // teleport behavior of timer.
	spellTimer->particleTimerEndSprite = 625; // sprite to use for end of timer function.
	spellTimer->particleTimerCountdownAction = 1;
	spellTimer->particleTimerCountdownSprite = 625;
	if ( target != nullptr )
	{
		spellTimer->particleTimerTarget = static_cast<Sint32>(target->getUID()); // get the target to teleport around.
	}
	spellTimer->particleTimerVariable1 = range; // distance of teleport in tiles
	if ( multiplayer == SERVER )
	{
		serverSpawnMiscParticles(this, PARTICLE_EFFECT_SHADOW_TELEPORT, 625);
	}
}

void Entity::shadowChooseWeapon(const Entity* target, double dist)
{
	if ( monsterSpecialState != 0 )
	{
		//Holding a weapon assigned from the special attack. Don't switch weapons.
		//messagePlayer(clientnum, "Shadow not choosing.");
		// handle idle teleporting to target
		if ( monsterSpecialState == SHADOW_TELEPORT_ONLY && monsterSpecialTimer == 0 )
		{
			monsterSpecialState = 0;
			serverUpdateEntitySkill(this, 33); // for clients to keep track of animation
		}
		return;
	}
	//messagePlayer(clientnum, "Shadow choosing.");

	Stat *myStats = getStats();
	if ( !myStats )
	{
		return;
	}

	int specialRoll = -1;

	bool inMeleeRange = monsterInMeleeRange(target, dist);

	if ( monsterSpecialTimer == 0 && (ticks % 10 == 0) && monsterAttack == 0 )
	{
		//messagePlayer(clientnum, "Preliminary special check.");
		Stat* targetStats = target->getStats();
		if ( !targetStats )
		{
			return;
		}

		/* THIS NEEDS TO BE ELSEWHERE, TO BE CALLED CONSTANTLY TO ALLOW SHADOW TO TELEPORT IF NO PATH/ DISTANCE IS TOO GREAT */

		// occurs less often against fellow monsters.
		specialRoll = local_rng.rand() % (20 + 50 * (target->behavior == &actMonster));

		int requiredRoll = 10;

		// check the roll
		if ( specialRoll < requiredRoll )
		//if ( local_rng.rand() % 150 )
		{
			//messagePlayer(clientnum, "Rolled the special!");
			node_t* node = nullptr;
			bool telemimic  = (local_rng.rand() % 4 == 0); //By default, 25% chance it'll telepotty instead of casting a spell.
			if ( monsterState != MONSTER_STATE_ATTACK )
			{
				//If it's hunting down the player, always want it to teleport and find them.
				telemimic = true;
				//messagePlayer(clientnum, "Forcing tele-mimic!");
			}

			if ( telemimic )
			{
				//Do the tele-mimic-invisibility special ability.
				//messagePlayer(clientnum, "Executing telemimic.");
				//monsterShadowInitialMimic = 0; //False!
				monsterSpecialTimer = MONSTER_SPECIAL_COOLDOWN_SHADOW_TELEMIMICINVISI_ATTACK;
				attack(MONSTER_POSE_MAGIC_WINDUP3, 0, nullptr);
				return;
			}

			//messagePlayer(clientnum, "Defaulting to spell.");
			node = chooseAttackSpellbookFromInventory();
			if ( node != nullptr )
			{
				//messagePlayer(clientnum, "Shadow equipped a spell!");
				swapMonsterWeaponWithInventoryItem(this, myStats, node, true, true);
				monsterSpecialState = SHADOW_SPELLCAST;
				serverUpdateEntitySkill(this, 33); // for clients to keep track of animation
				monsterHitTime = HITRATE * 2; // force immediate attack
				return;
			}
			else
			{
				//Always set the cooldown, even if didn't cast anything.
				monsterSpecialTimer = MONSTER_SPECIAL_COOLDOWN_SHADOW_SPELLCAST;
			}
		}
	}

	if ( inMeleeRange ) //Shadows are paunchy people, they don't like to shoost much.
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
	return;
}




