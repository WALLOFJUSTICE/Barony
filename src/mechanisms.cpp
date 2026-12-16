/*-------------------------------------------------------------------------------

	BARONY
	File: mechanism.cpp
	Desc: implements all mechanism related code

	Copyright 2013-2016 (c) Turning Wheel LLC, all rights reserved.
	See LICENSE for details.

-------------------------------------------------------------------------------*/

#include "main.hpp"
#include "game.hpp"
#include "stat.hpp"
#include "entity.hpp"
#include "engine/audio/sound.hpp"
#include "net.hpp"
#include "player.hpp"
#include "scores.hpp"
#include "mod_tools.hpp"
#include "collision.hpp"
#include "scrolls.hpp"

//Circuits do not overlap. They connect to all their neighbors, allowing for circuits to interfere with eachother.
static ConsoleVariable<bool> cvar_wire_debug("/wire_debug", false);
void signalGateANDOnReceive(Entity& gate, const bool powered, const int receivex, const int receivey);

void actCircuit(Entity* my)
{
	my->flags[PASSABLE] = true; // these should ALWAYS be passable. No exceptions
	if ( (svFlags & SV_FLAG_CHEATS) && *cvar_wire_debug )
	{
		my->flags[INVISIBLE] = false;
		my->sprite = 170;
	}
	else
	{
		my->sprite = 18;
		my->flags[INVISIBLE] = true;
	}
}

void Entity::circuitPowerOn()
{
	if (behavior == actCircuit && circuit_status && circuit_status != CIRCUIT_ON)
	{
		circuit_status = CIRCUIT_ON; //On.
		//TODO: Play a sound effect?

		updateCircuitNeighbors(); //This'll power on all neighbors that are unpowered.
	}
}

void Entity::circuitPowerOff()
{
	if (behavior == actCircuit && circuit_status != CIRCUIT_OFF)
	{
		circuit_status = CIRCUIT_OFF; //Off.
		//TODO: Play a sound effect?

		updateCircuitNeighbors(); //Send the poweroff signal to all neighbors.
	}
}

void Entity::updateCircuitNeighbors()
{
	//Send the power on or off signal to all neighboring circuits & mechanisms.
	list_t* neighbors = getPowerableNeighbors(); //Grab a list of all neighboring circuits and mechanisms.

	if (neighbors)
	{
		node_t* node = NULL;
		for (node = neighbors->first; node != NULL; node = node->next)
		{
			if (node->element)
			{
				Entity* powerable = (Entity*)(node->element);

				if (powerable)
				{
					if (powerable->behavior == actCircuit)
					{
						(circuit_status > 1) ? powerable->circuitPowerOn() : powerable->circuitPowerOff();
					}
					else if ( powerable->behavior == &::actSignalTimer )
					{
						int x1 = static_cast<int>(this->x / 16);
						int x2 = static_cast<int>(powerable->x / 16);
						int y1 = static_cast<int>(this->y / 16);
						int y2 = static_cast<int>(powerable->y / 16);
						//messagePlayer(0, "%d, %d, %d, %d", x1, x2, y1, y2);
						switch ( powerable->signalInputDirection )
						{
							case 0: // west
								if ( (x1 + 1) == x2 )
								{
									(circuit_status > 1) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
								}
								break;
							case 1: // south
								if ( (y1 - 1) == y2 )
								{
									(circuit_status > 1) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
								}
								break;
							case 2: // east
								if ( (x1 - 1) == x2 )
								{
									(circuit_status > 1) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
								}
								break;
							case 3: // north
								if ( (y1 + 1) == y2 )
								{
									(circuit_status > 1) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
								}
								break;
							default:
								break;
						}
					}
					else if ( powerable->behavior == &::actSignalGateAND )
					{
						int x1 = static_cast<int>(this->x / 16);
						int y1 = static_cast<int>(this->y / 16);
						//messagePlayer(0, "%d, %d, %d, %d", x1, x2, y1, y2);
						signalGateANDOnReceive(*powerable, circuit_status > 1, x1, y1);
					}
					else
					{
						(circuit_status > 1) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
					}
				}
			}
		}

		//Free the list.
		list_FreeAll(neighbors);
		free(neighbors);
	}
}









//I don't want an explicit mechanism entity.
//Rather, I want normal object entities, such as traps and whatever else will interact with circuits to have the variables necessary to function as a mechanism.
//Hence, no actMechanism(). Each individual entity will handle that in its own act() function.

void Entity::mechanismPowerOn()
{
	//if (skill)
	{
		circuit_status = CIRCUIT_ON;    //Power on.
	}
}

void Entity::mechanismPowerOff()
{
	//if (skill)
	{
		circuit_status = CIRCUIT_OFF;    //Power off.
	}
}


/*
 * skill[0] = power status.
 * * 0 = off
 * * 1 = on
 */


void actSwitch(Entity* my)
{
	//TODO: If powered on, and it detects a depowered neighbor, it should pulse that neighbor to turn on.
	//Thus, this function needs to be called periodically.
	//This is so that if a switch goes off and there's another switch on the network, the entire network shuts off regardless of the other switch's status.
	//So then when that second switch's actSwitch() comes up, and if it's on, it'll repower the entire network -- which will stay powered until ALL connected switches go off.
	my->flags[PASSABLE] = true; // these should ALWAYS be passable. No exceptions

	if ( my->ticks == 1 )
	{
		my->createWorldUITooltip();
	}

	if ( multiplayer != CLIENT )
	{
		for (int i = 0; i < MAXPLAYERS; ++i)
		{
			if ( selectedEntity[i] == my || client_selected[i] == my )
			{
				if (inrange[i])   //Act on it only if the player (or monster, if/when this is changed to support monster interaction?) is in range.
				{
					messagePlayer(i, MESSAGE_INTERACTION, Language::get(1110));
					playSoundEntity(my, 56, 64);
					my->toggleSwitch();
					Compendium_t::Events_t::eventUpdateWorld(i, Compendium_t::CPDM_LEVER_PULLED, "lever", 1);
				}
			}
		}
		if ( my->isInteractWithMonster() )
		{
			Entity* monsterInteracting = uidToEntity(my->interactedByMonster);
			if ( monsterInteracting && monsterInteracting->getMonsterTypeFromSprite() == GYROBOT )
			{
				Entity* leader = monsterInteracting->monsterAllyGetPlayerLeader();
				if ( leader )
				{
					achievementObserver.playerAchievements[monsterInteracting->monsterAllyIndex].checkPathBetweenObjects(leader, my, AchievementObserver::BARONY_ACH_LEVITANT_LACKEY);
					Compendium_t::Events_t::eventUpdateWorld(monsterInteracting->monsterAllyIndex, Compendium_t::CPDM_LEVER_FOLLOWER_PULLED, "lever", 1);
				}
			}
			my->toggleSwitch();
			my->clearMonsterInteract();
		}

		if (my->skill[0])
		{
			//Power on any neighbors that don't have power.
			my->switchUpdateNeighbors();
			//TODO: Alternatively, instead of using CPU cycles on this, have the recursive network shutdown alert any switches connected to it that are powered on that it's shutting down, so that they can repower the network come next frame.
		}
	}
	else
	{
		my->flags[NOUPDATE] = true;
	}

	// Rotate the switch when it is on/off.
	if ( my->skill[0] )
	{
		if ( my->roll > -PI / 4 )
		{
			my->roll -= std::max<real_t>((my->roll + PI / 4) / 2, .05);
		}
		else
		{
			my->roll = -PI / 4;
		}
	}
	else
	{
		if ( my->roll < PI / 4 )
		{
			my->roll += std::max<real_t>(-(my->roll - PI / 4) / 2, .05);
		}
		else
		{
			my->roll = PI / 4;
		}
	}
}

void actSwitchWithTimer(Entity* my)
{
	my->flags[PASSABLE] = true; // these should ALWAYS be passable. No exceptions

	if ( my->ticks == 1 )
	{
		my->createWorldUITooltip();
	}

	if ( multiplayer != CLIENT )
	{
		int i = 0;
		for ( i = 0; i < MAXPLAYERS; ++i )
		{
			if ( selectedEntity[i] == my || client_selected[i] == my )
			{
				// server/client has clicked on the entity.
				if ( inrange[i] )   //Act on it only if the player (or monster, if/when this is changed to support monster interaction?) is in range.
				{
					switch ( my->leverStatus )
					{
						case 0:
							messagePlayer(i, MESSAGE_INTERACTION, Language::get(2360));
							break;
						case 1:
							messagePlayer(i, MESSAGE_INTERACTION, Language::get(2361));
							break;
						case 2:
							messagePlayer(i, MESSAGE_INTERACTION, Language::get(2362));
							break;
						default:
							messagePlayer(i, MESSAGE_INTERACTION, Language::get(2363));
							break;
					}

					if ( my->leverStatus < 3 )
					{
						++my->leverStatus;
						playSoundEntity(my, 248, 64);
						serverUpdateEntitySkill(my, 1);
						if ( my->leverStatus == 3 )
						{
							playSoundEntity(my, 56, 64);
							my->toggleSwitch();
						}
					}
				}
			}
		}

		if ( my->leverStatus == 4 )
		{
			//Power on any neighbors that don't have power.
			my->switchUpdateNeighbors();
			//TODO: Alternatively, instead of using CPU cycles on this, have the recursive network shutdown alert any switches connected to it that are powered on that it's shutting down, so that they can repower the network come next frame.
		}
	}
	else
	{
		my->flags[NOUPDATE] = true;
	}

	// Rotate the switch when it is on/off.
	if ( my->leverStatus == 0 )
	{
		if ( my->roll > -PI / 4 )
		{
			my->roll -= std::max<real_t>((my->roll + PI / 4) / 2, .05);
		}
		else
		{
			my->roll = -PI / 4;
		}
	}
	else if (my->leverStatus == 1 ) // 1/3 of the way up
	{
		if ( my->roll < -PI / 12 )
		{
			my->roll += std::max<real_t>(-(my->roll + PI / 12) / 8, .02);
		}
		else
		{
			my->roll = -PI / 12;
		}
	}
	else if ( my->leverStatus == 2 ) // 2/3 of the way up
	{
		if ( my->roll < PI / 12 )
		{
			my->roll += std::max<real_t>(-(my->roll - PI / 12) / 8, .02);
		}
		else
		{
			my->roll = PI / 12;
		}
	}
	else if ( my->leverStatus == 3 ) // all the way up
	{
		if ( my->roll < PI / 4 )
		{
			my->roll += std::max<real_t>(-(my->roll - PI / 4) / 4, .02);
		}
		else
		{
			my->roll = PI / 4;
			if ( multiplayer != CLIENT )
			{
				my->leverStatus = 4;
				serverUpdateEntitySkill(my, 1);
			}
		}
	}
	else if ( my->leverStatus == 4 ) // ticking down
	{
		if ( my->roll > -PI / 12 )
		{
			my->roll -= (PI / 3) / static_cast<real_t>(my->leverTimerTicks); // move slowly towards 2/3rds of the resting point
			if ( my->ticks % 10 == 0 )
			{
				playSoundEntityLocal(my, 247, 32);
			}
		}
		else
		{
			my->roll = -PI / 12;
			if ( multiplayer != CLIENT )
			{
				playSoundEntity(my, 56, 64);
				my->leverStatus = 0;
				serverUpdateEntitySkill(my, 1);
				my->toggleSwitch();
			}
		}
	}
}

#define TRAP_ON my->skill[0]
void actTrap(Entity* my)
{
	if ( (svFlags & SV_FLAG_CHEATS) && *cvar_wire_debug )
	{
		my->flags[INVISIBLE] = false;
	}
	else
	{
		my->flags[INVISIBLE] = true;
	}

	// activates circuit when certain entities are occupying its tile
	node_t* node;
	Entity* entity;
	bool somebodyonme = false;
	my->flags[PASSABLE] = true; // these should ALWAYS be passable. No exceptions

	if ( TRAP_ON )
	{
		my->switchUpdateNeighbors();
	}

	std::vector<list_t*> entLists = TileEntityList.getEntitiesWithinRadiusAroundEntity(my, 2);
	for ( std::vector<list_t*>::iterator it = entLists.begin(); it != entLists.end() && !somebodyonme; ++it )
	{
		list_t* currentList = *it;
		for ( node = currentList->first; node != nullptr; node = node->next )
		{
			entity = (Entity*)node->element;
			if ( entity->behavior == &actItem && entity->flags[INVISIBLE] )
			{
				continue;
			}
			if ( entity->behavior == &actPlayer || entity->behavior == &actItem 
				|| (entity->behavior == &actMonster && !entity->isInertMimic()) || entity->behavior == &actBoulder
				|| entity->behavior == &actBomb || entity->behavior == &actDecoyBox )
			{
				if ( floor(entity->x / 16) == floor(my->x / 16) && floor(entity->y / 16) == floor(my->y / 16) )
				{
					switch ( my->pressurePlateTriggerType )
					{
					default:
					case Entity::PRESSURE_PLATE_DEFAULT_ALL:
						break;
					case Entity::PRESSURE_PLATE_PLAYERS:
						if ( entity->behavior != &actPlayer )
						{
							continue;
						}
						break;
					case Entity::PRESSURE_PLATE_MONSTERS:
						if ( entity->behavior != &actMonster )
						{
							continue;
						}
						break;
					case Entity::PRESSURE_PLATE_ITEMS:
						if ( entity->behavior != &actItem )
						{
							continue;
						}
						break;
					case Entity::PRESSURE_PLATE_BOULDERS:
						if ( entity->behavior != &actBoulder )
						{
							continue;
						}
						break;
					case Entity::PRESSURE_PLATE_PLAYERS_OR_MONSTERS:
						if ( !(entity->behavior == &actPlayer || entity->behavior == &actMonster) )
						{
							continue;
						}
						break;
					case Entity::PRESSURE_PLATE_PLAYERS_OR_ALLIES:
						if ( !(entity->behavior == &actPlayer || (entity->behavior == &actMonster && entity->monsterAllyGetPlayerLeader())) )
						{
							continue;
						}
						break;
					case Entity::PRESSURE_PLATE_MONSTERS_NON_ALLY:
						if ( entity->behavior != &actMonster )
						{
							continue;
						}
						if ( entity->monsterAllyGetPlayerLeader() )
						{
							continue; // non allies only 
						}
						break;
					}

					if ( entity->behavior == &actMonster && entity->getMonsterTypeFromSprite() == DUCK_SMALL
						&& entity->monsterSpecialState == DUCK_RETURN )
					{
						continue;
					}

					somebodyonme = true;
					if ( !TRAP_ON )
					{
						my->toggleSwitch();
						TRAP_ON = 1;
					}
					break;
				}
			}
		}
	}
	if ( !somebodyonme )
	{
		if ( TRAP_ON )
		{
			my->toggleSwitch();
			TRAP_ON = 0;
		}
	}
}

#define TRAPPERMANENT_ON my->skill[0]
void actTrapPermanent(Entity* my)
{
	if ( (svFlags & SV_FLAG_CHEATS) && *cvar_wire_debug )
	{
		my->flags[INVISIBLE] = false;
	}
	else
	{
		my->flags[INVISIBLE] = true;
	}

	// activates circuit when certain entities are occupying its tile
	// unlike actTrap, never deactivates
	node_t* node;
	Entity* entity;
	my->flags[PASSABLE] = true; // these should ALWAYS be passable. No exceptions

	if ( !strcmp(map.name, "Boss") )
	{
		for ( node = map.creatures->first; node != nullptr; node = node->next ) //Only looking at players? Don't search full map.entities.
		{
			entity = (Entity*)node->element;
			if ( entity->behavior == &actPlayer )
			{
				if ( entity->x < 26 * 16 || entity->y < 6 * 16 || entity->y >= 26 * 16 )   // hardcoded, I know...
				{
					return;
				}
			}
		}
	}
	else if ( !strcmp(map.name, "Sanctum") )
	{
		if ( my->x > 50 * 16 )
		{
			// exit gate, act abnormal!
			bool monsterAlive = false;
			for ( node = map.creatures->first; node != nullptr; node = node->next )
			{
				entity = (Entity*)node->element;
				if ( entity->behavior == &actMonster && (entity->getRace() == LICH_FIRE || entity->getRace() == LICH_ICE) )
				{
					monsterAlive = true;
				}
			}
			if ( !monsterAlive )
			{
				// turn on when safe.
				TRAPPERMANENT_ON = 1;
			}
		}
		else if ( my->x < 27 * 16 )
		{
			// entry gates, act normal!
		}
		else
		{
			// fight trigger plates, wait for players to assemble.
			for ( node = map.creatures->first; node != nullptr; node = node->next ) //Only looking at players? Don't search full map.entities.
			{
				entity = (Entity*)node->element;
				if ( entity->behavior == &actPlayer )
				{
					if ( entity->x < 29 * 16 )   // hardcoded, I know...
					{
						return;
					}
				}
			}
		}
	}

	if ( TRAPPERMANENT_ON )
	{
		my->switchUpdateNeighbors();
	}
	else
	{
		if ( my->skill[1] == 1 )
		{
			// skip checking for entities.
			return;
		}
		std::vector<list_t*> entLists = TileEntityList.getEntitiesWithinRadiusAroundEntity(my, 2);
		for ( std::vector<list_t*>::iterator it = entLists.begin(); it != entLists.end(); ++it )
		{
			list_t* currentList = *it;
			for ( node = currentList->first; node != nullptr; node = node->next )
			{
				entity = (Entity*)node->element;
				if ( entity->behavior == &actItem && entity->flags[INVISIBLE] )
				{
					continue;
				}
				if ( entity->behavior == &actPlayer || entity->behavior == &actItem 
					|| (entity->behavior == &actMonster && !entity->isInertMimic()) || entity->behavior == &actBoulder
					|| entity->behavior == &actBomb || entity->behavior == &actDecoyBox )
				{
					if ( floor(entity->x / 16) == floor(my->x / 16) && floor(entity->y / 16) == floor(my->y / 16) )
					{
						switch ( my->pressurePlateTriggerType )
						{
						default:
						case Entity::PRESSURE_PLATE_DEFAULT_ALL:
							break;
						case Entity::PRESSURE_PLATE_PLAYERS:
							if ( entity->behavior != &actPlayer )
							{
								continue;
							}
							break;
						case Entity::PRESSURE_PLATE_MONSTERS:
							if ( entity->behavior != &actMonster )
							{
								continue;
							}
							break;
						case Entity::PRESSURE_PLATE_ITEMS:
							if ( entity->behavior != &actItem )
							{
								continue;
							}
							break;
						case Entity::PRESSURE_PLATE_BOULDERS:
							if ( entity->behavior != &actBoulder )
							{
								continue;
							}
							break;
						case Entity::PRESSURE_PLATE_PLAYERS_OR_MONSTERS:
							if ( !(entity->behavior == &actPlayer || entity->behavior == &actMonster) )
							{
								continue;
							}
							break;
						case Entity::PRESSURE_PLATE_PLAYERS_OR_ALLIES:
							if ( !(entity->behavior == &actPlayer || (entity->behavior == &actMonster && entity->monsterAllyGetPlayerLeader())) )
							{
								continue;
							}
							break;
						case Entity::PRESSURE_PLATE_MONSTERS_NON_ALLY:
							if ( entity->behavior != &actMonster )
							{
								continue;
							}
							if ( entity->monsterAllyGetPlayerLeader() )
							{
								continue; // non allies only 
							}
							break;
						}

						if ( entity->behavior == &actMonster && entity->getMonsterTypeFromSprite() == DUCK_SMALL
							&& entity->monsterSpecialState == DUCK_RETURN )
						{
							continue;
						}

						my->toggleSwitch();
						TRAPPERMANENT_ON = 1;
					}
				}
			}
		}
	}
}

//This is called when the switch is toggled by the player.
void Entity::toggleSwitch(int skillIndexForPower)
{
	//If off, power on and send poweron signal. If on, power off and send poweroff signal.
	if ( skillIndexForPower < 0 )
	{
		skillIndexForPower = 0;
	}
	Sint32& switchPower = skill[skillIndexForPower];
	switchPower = (switchPower == SWITCH_UNPOWERED);
	serverUpdateEntitySkill(this, skillIndexForPower);

	//(my->skill[0]) ? my->sprite = 171 : my->sprite = 168;

	list_t* neighbors = getPowerableNeighbors(); //Grab a list of all neighboring circuits and mechanisms.

	if (neighbors)
	{
		node_t* node = NULL;
		for (node = neighbors->first; node != NULL; node = node->next)
		{
			if (node->element)
			{
				Entity* powerable = (Entity*)(node->element);

				if (powerable)
				{
					if (powerable->behavior == actCircuit)
					{
						(switchPower) ? powerable->circuitPowerOn() : powerable->circuitPowerOff();
					}
					else if ( powerable->behavior == &::actSignalTimer )
					{
						int x1 = static_cast<int>(this->x / 16);
						int x2 = static_cast<int>(powerable->x / 16);
						int y1 = static_cast<int>(this->y / 16);
						int y2 = static_cast<int>(powerable->y / 16);
						//messagePlayer(0, "%d, %d, %d, %d", x1, x2, y1, y2);
						switch ( powerable->signalInputDirection )
						{
							case 0: // west
								if ( (x1 + 1) == x2 )
								{
									(switchPower) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
								}
								break;
							case 1: // south
								if ( (y1 - 1) == y2 )
								{
									(switchPower) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
								}
								break;
							case 2: // east
								if ( (x1 - 1) == x2 )
								{
									(switchPower) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
								}
								break;
							case 3: // north
								if ( (y1 + 1) == y2 )
								{
									(switchPower) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
								}
								break;
							default:
								break;
						}
					}
					else if ( powerable->behavior == &::actSignalGateAND )
					{
						int x1 = static_cast<int>(this->x / 16);
						int y1 = static_cast<int>(this->y / 16);
						//messagePlayer(0, "%d, %d, %d, %d", x1, x2, y1, y2);
						signalGateANDOnReceive(*powerable, switchPower, x1, y1);
					}
					else
					{
						(switchPower) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
					}
				}
			}
		}

		list_FreeAll(neighbors); //Free the list.
		free(neighbors);
	}
}

void Entity::switchUpdateNeighbors()
{
	list_t* neighbors = getPowerableNeighbors(); //Grab a list of all neighboring circuits and mechanisms.

	if (neighbors)
	{
		node_t* node = NULL;
		for (node = neighbors->first; node != NULL; node = node->next)
		{
			if (node->element)
			{
				Entity* powerable = (Entity*)(node->element);

				if (powerable)
				{
					if (powerable->circuit_status != CIRCUIT_ON)
					{
						if (powerable->behavior == actCircuit)
						{
							powerable->circuitPowerOn();
						}
						else if ( powerable->behavior == &::actSignalTimer )
						{
							int x1 = static_cast<int>(this->x / 16);
							int x2 = static_cast<int>(powerable->x / 16);
							int y1 = static_cast<int>(this->y / 16);
							int y2 = static_cast<int>(powerable->y / 16);
							//messagePlayer(0, "%d, %d, %d, %d", x1, x2, y1, y2);
							switch ( powerable->signalInputDirection )
							{
								case 0: // west
									if ( (x1 + 1) == x2 )
									{
										powerable->mechanismPowerOn();
									}
									break;
								case 1: // south
									if ( (y1 - 1) == y2 )
									{
										powerable->mechanismPowerOn();
									}
									break;
								case 2: // east
									if ( (x1 - 1) == x2 )
									{
										powerable->mechanismPowerOn();
									}
									break;
								case 3: // north
									if ( (y1 + 1) == y2 )
									{
										powerable->mechanismPowerOn();
									}
									break;
								default:
									break;
							}
						}
						else if ( powerable->behavior == &::actSignalGateAND )
						{
							int x1 = static_cast<int>(this->x / 16);
							int y1 = static_cast<int>(this->y / 16);
							//messagePlayer(0, "%d, %d, %d, %d", x1, x2, y1, y2);
							signalGateANDOnReceive(*powerable, true, x1, y1);
						}
						else
						{
							powerable->mechanismPowerOn();
						}
					}
				}
			}
		}

		list_FreeAll(neighbors); //Free the list.
		free(neighbors);
	}
}

void getPowerablesOnTile(int x, int y, list_t** list)
{

	//Take the return value of checkTileForEntity() and sort that list for powerables.
	//if (entity->powerable == true)
	//And then free the list returned by checkTileForEntity.

	//Right. First, grab all the entities on the tile.
	list_t* entities = NULL;
	entities = checkTileForEntity(x, y);

	if (!entities)
	{
		return;    //No use continuing, got no entities.
	}

	node_t* node = NULL;
	node_t* node2 = NULL;
	//Loop through the list of entities.
	for (node = entities->first; node != NULL; node = node->next)
	{
		if (node->element)
		{
			Entity* entity = (Entity*) node->element;
			//Check if the entity is powerable.
			if (entity && entity->skill[28])   //If skill 28 = 0, the entity is not a powerable.
			{
				//If this is the first powerable found, the list needs to be created.
				if (!(*list))
				{
					*list = (list_t*) malloc(sizeof(list_t));
					(*list)->first = NULL;
					(*list)->last = NULL;
				}

				//Add the current entity to it.
				node2 = list_AddNodeLast(*list);
				node2->element = entity;
				node2->deconstructor = &emptyDeconstructor;
			}
		}
	}

	/*if (entities)
	{
		list_FreeAll(entities);
		free(entities);
	}*/

	//return return_val;
}

list_t* Entity::getPowerableNeighbors()
{
	list_t* return_val = NULL;


	int tx = x / 16;
	int ty = y / 16;

	getPowerablesOnTile(tx, ty, &return_val); //Check current tile
	getPowerablesOnTile(tx - 1, ty, &return_val); //Check tile to the left.
	getPowerablesOnTile(tx + 1, ty, &return_val); //Check tile to the right.
	getPowerablesOnTile(tx, ty - 1, &return_val); //Check tile up.
	getPowerablesOnTile(tx, ty + 1, &return_val); //Check tile down.
	//getPowerablesOnTile(tx - 1, ty - 1, &return_val); //Check tile diagonal up left.
	//getPowerablesOnTile(tx + 1, ty - 1, &return_val); //Check tile diagonal up right.
	//getPowerablesOnTile(tx - 1, ty + 1, &return_val); //Check tile diagonal down left.
	//getPowerablesOnTile(tx + 1, ty + 1, &return_val); //Check tile diagonal down right.

	return return_val;
}

void actSoundSource(Entity* my)
{
	if ( !my )
	{
		return;
	}

	my->actSoundSource();
}

void Entity::actSoundSource()
{
#ifdef SOUND
	if ( multiplayer == CLIENT )
	{
		return;
	}

	if ( soundSourceDelay > 0 && soundSourceDelayCounter == 0 )
	{
		soundSourceDelayCounter = soundSourceDelay;
	}

	if ( circuit_status == CIRCUIT_ON )
	{
		// received power
		if ( soundSourceDelayCounter > 0 )
		{
			--soundSourceDelayCounter;
			if ( soundSourceDelayCounter != 0 )
			{
				return;
			}
		}
		if ( !soundSourceFired )
		{
			soundSourceFired = 1;
			if ( soundSourceToPlay >= 0 && soundSourceToPlay < numsounds )
			{
				if ( soundSourceOrigin == 1 )
				{
					for ( int c = 0; c < MAXPLAYERS; ++c )
					{
						playSoundPlayer(c, soundSourceToPlay, soundSourceVolume);
					}
				}
				else
				{
					playSoundEntity(this, soundSourceToPlay, soundSourceVolume);
				}
			}
		}
	}
	else if ( circuit_status == CIRCUIT_OFF )
	{
		if ( soundSourceDelay > 0 )
		{
			soundSourceDelayCounter = soundSourceDelay;
		}
		if ( soundSourceFired && !soundSourceLatchOn )
		{
			soundSourceFired = 0;
		}
	}
#endif // SOUND
}

#define SIGNALTIMER_DELAYCOUNT skill[6]
#define SIGNALTIMER_TIMERCOUNT skill[7]
#define SIGNALTIMER_REPEATCOUNT skill[8]
#define SIGNAL_INIT skill[11]

void actSignalTimer(Entity* my)
{
	if ( !my )
	{
		return;
	}

	my->actSignalTimer();
}

void Entity::actSignalTimer()
{
	if ( multiplayer == CLIENT )
	{
		return;
	}

	int tx = x / 16;
	int ty = y / 16;
	list_t *neighbors = nullptr;
	bool updateNeighbors = false;
	if ( !SIGNAL_INIT )
	{
		SIGNAL_INIT = 1;
		if ( signalInvertOutput != 0 )
		{
			updateNeighbors = true; // once off power the neighbours since needs an external kick
		}
	}

	if ( circuit_status == CIRCUIT_ON || signalTimerLatchInput == 2 )
	{
		if ( signalTimerLatchInput == 1 )
		{
			signalTimerLatchInput = 2;
		}
		if ( signalActivateDelay > 0 && SIGNALTIMER_DELAYCOUNT == 0 && switch_power == SWITCH_UNPOWERED )
		{
			SIGNALTIMER_DELAYCOUNT = signalActivateDelay;
		}
		if ( SIGNALTIMER_DELAYCOUNT > 0 )
		{
			--SIGNALTIMER_DELAYCOUNT;
			if ( SIGNALTIMER_DELAYCOUNT != 0 )
			{
				return;
			}
		}
		if ( switch_power == SWITCH_UNPOWERED )
		{
			switch_power = SWITCH_POWERED;
			updateNeighbors = true;
			if ( signalTimerRepeatCount > 0 && SIGNALTIMER_REPEATCOUNT <= 0 )
			{
				SIGNALTIMER_REPEATCOUNT = signalTimerRepeatCount;
			}
		}
		else if ( signalTimerInterval > 0 )
		{
			if ( SIGNALTIMER_TIMERCOUNT == 0 )
			{
				SIGNALTIMER_TIMERCOUNT = signalTimerInterval;
			}
			if ( SIGNALTIMER_TIMERCOUNT > 0 )
			{
				--SIGNALTIMER_TIMERCOUNT;
				if ( SIGNALTIMER_TIMERCOUNT != 0 )
				{
					return;
				}
			}
			if ( switch_power == SWITCH_POWERED )
			{
				switch_power = 2;
				updateNeighbors = true;
			}
			else
			{
				if ( signalTimerRepeatCount > 0 )
				{
					if ( SIGNALTIMER_REPEATCOUNT > 1 )
					{
						switch_power = SWITCH_POWERED;
						updateNeighbors = true;
						--SIGNALTIMER_REPEATCOUNT;
					}
				}
				else
				{
					switch_power = SWITCH_POWERED;
					updateNeighbors = true;
				}
			}
		}
	}
	else if ( circuit_status == CIRCUIT_OFF && signalTimerLatchInput == 0 )
	{
		if ( switch_power != SWITCH_UNPOWERED )
		{
			switch_power = SWITCH_UNPOWERED;
			updateNeighbors = true;
		}
		if ( signalTimerInterval > 0 )
		{
			SIGNALTIMER_TIMERCOUNT = signalTimerInterval;
		}
		if ( signalTimerRepeatCount > 0 )
		{
			SIGNALTIMER_REPEATCOUNT = signalTimerRepeatCount;
		}
	}

	if ( updateNeighbors )
	{
		switch ( signalInputDirection )
		{
			case 0: // west
				getPowerablesOnTile(tx + 1, ty, &neighbors); //Check tile to the left.
				break;
			case 1: // south
				getPowerablesOnTile(tx, ty - 1, &neighbors); //Check tile to the north.
				break;
			case 2: // east
				getPowerablesOnTile(tx - 1, ty, &neighbors); //Check tile to the right.
				break;
			case 3: // north
				getPowerablesOnTile(tx, ty + 1, &neighbors); //Check tile to the south
				break;
		}
		if ( neighbors != nullptr )
		{
			bool power_to_neighbors = ((signalInvertOutput == 0) ? (switch_power == SWITCH_POWERED) : (!(switch_power == SWITCH_POWERED)));
			node_t* node = nullptr;
			for ( node = neighbors->first; node != nullptr; node = node->next )
			{
				if ( node->element )
				{
					Entity* powerable = (Entity*)(node->element);

					if ( powerable )
					{
						if ( powerable->behavior == actCircuit )
						{
							(power_to_neighbors) ? powerable->circuitPowerOn() : powerable->circuitPowerOff();
						}
						else
						{
							if ( powerable->behavior == &::actSignalTimer )
							{
								switch ( powerable->signalInputDirection )
								{
									case 0: // west
										if ( static_cast<int>(this->x / 16) == static_cast<int>((powerable->x / 16) - 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									case 1: // south
										if ( static_cast<int>(this->y / 16) == static_cast<int>((powerable->y / 16) - 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									case 2: // east
										if ( static_cast<int>(this->x / 16) == static_cast<int>((powerable->x / 16) + 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									case 3: // north
										if ( static_cast<int>(this->y / 16) == static_cast<int>((powerable->y / 16) + 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									default:
										break;
								}
							}
							else if ( powerable->behavior == &::actSignalGateAND )
							{
								int x1 = static_cast<int>(this->x / 16);
								int y1 = static_cast<int>(this->y / 16);
								//messagePlayer(0, "%d, %d, %d, %d", x1, x2, y1, y2);
								signalGateANDOnReceive(*powerable, power_to_neighbors, x1, y1);
							}
							else
							{
								(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
							}
						}
					}
				}
			}
			list_FreeAll(neighbors); //Free the list.
			free(neighbors);
		}
	}
}

void actSignalGateAND(Entity* my)
{
	if ( !my )
	{
		return;
	}

	my->actSignalGateAND();
}

struct SignalGate_t
{
	enum SignalGateDir
	{
		DIR_EAST,
		DIR_SOUTH,
		DIR_WEST,
		DIR_NORTH
	};
	std::map<int, std::vector<SignalGateDir>> recvDirs =
	{
		{ DIR_EAST + 0, {DIR_SOUTH, DIR_NORTH}},
		{ DIR_EAST + 4, {DIR_SOUTH, DIR_WEST}},
		{ DIR_EAST + 8, {DIR_WEST, DIR_NORTH}},
		{ DIR_SOUTH + 0, {DIR_EAST, DIR_WEST}},
		{ DIR_SOUTH + 4, {DIR_NORTH, DIR_WEST}},
		{ DIR_SOUTH + 8, {DIR_EAST, DIR_NORTH}},
		{ DIR_WEST + 0, {DIR_SOUTH, DIR_NORTH}},
		{ DIR_WEST + 4, {DIR_EAST, DIR_NORTH}},
		{ DIR_WEST + 8, {DIR_SOUTH, DIR_EAST}},
		{ DIR_NORTH + 0, {DIR_EAST, DIR_WEST}},
		{ DIR_NORTH + 4, {DIR_EAST, DIR_SOUTH}},
		{ DIR_NORTH + 8, {DIR_SOUTH, DIR_WEST}}
	};
};

SignalGate_t SignalGateProps;

void signalGateANDOnReceive(Entity& gate, const bool powered, const int receivex, const int receivey)
{
	int x = static_cast<int>(gate.x / 16);
	int y = static_cast<int>(gate.y / 16);

	auto& dirsAllowed = SignalGateProps.recvDirs[gate.signalInputDirection];
	Uint32 bits = 0;
	bool foundResult = false;
	for ( auto dir : dirsAllowed )
	{
		bits |= (1 << dir);
		bool res = false;
		if ( dir == SignalGate_t::DIR_EAST )
		{
			if ( receivey == y && ((receivex - 1) == x) )
			{
				res = true;
			}
		}
		else if ( dir == SignalGate_t::DIR_SOUTH )
		{
			if ( receivex == x && ((receivey - 1) == y) )
			{
				res = true;
			}
		}
		else if ( dir == SignalGate_t::DIR_WEST )
		{
			if ( receivey == y && ((receivex + 1) == x) )
			{
				res = true;
			}
		}
		else if ( dir == SignalGate_t::DIR_NORTH )
		{
			if ( receivex == x && ((receivey + 1) == y) )
			{
				res = true;
			}
		}

		if ( res )
		{
			if ( powered )
			{
				gate.signalGateANDPowerCount |= (1 << dir);
			}
			else
			{
				gate.signalGateANDPowerCount &= ~(1 << dir);
			}
			foundResult = true;
		}
	}

	if ( foundResult )
	{
		if ( gate.signalGateANDPowerCount == bits )
		{
			gate.skill[28] = 2;
		}
		else
		{
			gate.skill[28] = 1;
		}
	}
}

void Entity::actSignalGateAND()
{
	if ( multiplayer == CLIENT )
	{
		return;
	}

	int tx = x / 16;
	int ty = y / 16;
	list_t* neighbors = nullptr;
	bool updateNeighbors = false;
	if ( !SIGNAL_INIT )
	{
		SIGNAL_INIT = 1;
		if ( signalInvertOutput != 0 )
		{
			updateNeighbors = true; // once off power the neighbours since needs an external kick
		}
	}

	if ( circuit_status == CIRCUIT_ON || signalTimerLatchInput == 2 )
	{
		if ( signalTimerLatchInput == 1 )
		{
			signalTimerLatchInput = 2;
		}
		if ( signalActivateDelay > 0 && SIGNALTIMER_DELAYCOUNT == 0 && switch_power == SWITCH_UNPOWERED )
		{
			SIGNALTIMER_DELAYCOUNT = signalActivateDelay;
		}
		if ( SIGNALTIMER_DELAYCOUNT > 0 )
		{
			--SIGNALTIMER_DELAYCOUNT;
			if ( SIGNALTIMER_DELAYCOUNT != 0 )
			{
				return;
			}
		}
		if ( switch_power == SWITCH_UNPOWERED )
		{
			switch_power = SWITCH_POWERED;
			updateNeighbors = true;
			if ( signalTimerRepeatCount > 0 && SIGNALTIMER_REPEATCOUNT <= 0 )
			{
				SIGNALTIMER_REPEATCOUNT = signalTimerRepeatCount;
			}
		}
		else if ( signalTimerInterval > 0 )
		{
			if ( SIGNALTIMER_TIMERCOUNT == 0 )
			{
				SIGNALTIMER_TIMERCOUNT = signalTimerInterval;
			}
			if ( SIGNALTIMER_TIMERCOUNT > 0 )
			{
				--SIGNALTIMER_TIMERCOUNT;
				if ( SIGNALTIMER_TIMERCOUNT != 0 )
				{
					return;
				}
			}
			if ( switch_power == SWITCH_POWERED )
			{
				switch_power = 2;
				updateNeighbors = true;
			}
			else
			{
				if ( signalTimerRepeatCount > 0 )
				{
					if ( SIGNALTIMER_REPEATCOUNT > 1 )
					{
						switch_power = SWITCH_POWERED;
						updateNeighbors = true;
						--SIGNALTIMER_REPEATCOUNT;
					}
				}
				else
				{
					switch_power = SWITCH_POWERED;
					updateNeighbors = true;
				}
			}
		}
	}
	else if ( circuit_status == CIRCUIT_OFF && signalTimerLatchInput == 0 )
	{
		if ( switch_power != SWITCH_UNPOWERED )
		{
			switch_power = SWITCH_UNPOWERED;
			updateNeighbors = true;
		}
		if ( signalTimerInterval > 0 )
		{
			SIGNALTIMER_TIMERCOUNT = signalTimerInterval;
		}
		if ( signalTimerRepeatCount > 0 )
		{
			SIGNALTIMER_REPEATCOUNT = signalTimerRepeatCount;
		}
	}

	if ( updateNeighbors )
	{
		switch ( signalInputDirection % 4 )
		{
		case 0: // east
			getPowerablesOnTile(tx + 1, ty, &neighbors);
			break;
		case 1: // south
			getPowerablesOnTile(tx, ty + 1, &neighbors);
			break;
		case 2: // east
			getPowerablesOnTile(tx - 1, ty, &neighbors);
			break;
		case 3: // north
			getPowerablesOnTile(tx, ty - 1, &neighbors);
			break;
		}
		if ( neighbors != nullptr )
		{
			bool power_to_neighbors = ((signalInvertOutput == 0) ? (switch_power == SWITCH_POWERED) : (!(switch_power == SWITCH_POWERED)));

			node_t* node = nullptr;
			for ( node = neighbors->first; node != nullptr; node = node->next )
			{
				if ( node->element )
				{
					Entity* powerable = (Entity*)(node->element);

					if ( powerable )
					{
						if ( powerable->behavior == actCircuit )
						{
							(power_to_neighbors) ? powerable->circuitPowerOn() : powerable->circuitPowerOff();
						}
						else
						{
							if ( powerable->behavior == &::actSignalTimer )
							{
								switch ( powerable->signalInputDirection )
								{
								case 0: // west
									if ( static_cast<int>(this->x / 16) == static_cast<int>((powerable->x / 16) - 1) )
									{
										(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
									}
									break;
								case 1: // south
									if ( static_cast<int>(this->y / 16) == static_cast<int>((powerable->y / 16) - 1) )
									{
										(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
									}
									break;
								case 2: // east
									if ( static_cast<int>(this->x / 16) == static_cast<int>((powerable->x / 16) + 1) )
									{
										(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
									}
									break;
								case 3: // north
									if ( static_cast<int>(this->y / 16) == static_cast<int>((powerable->y / 16) + 1) )
									{
										(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
									}
									break;
								default:
									break;
								}
							}
							else if ( powerable->behavior == &::actSignalGateAND )
							{
								int x1 = static_cast<int>(this->x / 16);
								int y1 = static_cast<int>(this->y / 16);
								//messagePlayer(0, "%d, %d, %d, %d", x1, x2, y1, y2);
								signalGateANDOnReceive(*powerable, power_to_neighbors, x1, y1);
							}
							else
							{
								(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
							}
						}
					}
				}
			}
			list_FreeAll(neighbors); //Free the list.
			free(neighbors);
		}
	}
}

void actWallButton(Entity* my)
{
	if ( !my )
	{
		return;
	}

	my->actWallButton();
}

void Entity::actWallButton()
{
	if ( this->ticks == 1 )
	{
		createWorldUITooltip();
	}
	node_t* nextnode = nullptr;
	Entity* key = nullptr;
	for ( node_t* node = this->children.first; node != nullptr; node = nextnode )
	{
		nextnode = node->next;
		if ( node->element != nullptr )
		{
			key = (Entity*)node->element;
		}
	}

	// check wall behind me. (e.g mined or destroyed then remove lock)
	int checkx = x + (wallLockDir == 0 ? -8 : (wallLockDir == 2 ? 8 : 0));
	int checky = y + (wallLockDir == 1 ? -8 : (wallLockDir == 3 ? 8 : 0));
	checkx = checkx >> 4;
	checky = checky >> 4;
	if ( !map.tiles[OBSTACLELAYER + checky * MAPLAYERS + checkx * MAPLAYERS * map.height] )
	{
		if ( key )
		{
			list_RemoveNode(key->mynode);
		}
		list_RemoveNode(mynode);
		return;
	}

	static ConsoleVariable<float> cvar_wall_button_key_z("/wall_button_key_z", 0.5);

	bool updateNeighbors = false;
	if ( wallLockPower > 0 )
	{
		--wallLockPower;
		if ( ticks % 10 == 0 )
		{
			playSoundEntityLocal(this, 247, 32);
		}

		if ( multiplayer != CLIENT )
		{
			if ( wallLockPower == 0 )
			{
				if ( wallLockState == 1 )
				{
					wallLockState = 0;
					serverUpdateEntitySkill(this, 0);
					updateNeighbors = true;
					playSoundEntity(this, 56, 64);
				}
			}
		}
	}

	if ( multiplayer != CLIENT )
	{
		if ( !wallLockInit )
		{
			wallLockInit = 1;
			if ( key )
			{
				key->fskill[0] = 0.25;
			}
			if ( wallLockInvertPower != 0 )
			{
				updateNeighbors = true; // once off power the neighbours since needs an external kick
			}
		}

		int player = -1;
		bool interacted = false;
		bool shotByArrow = false;
		if ( wallLockPlayerInteracting > 0 )
		{
			player = wallLockPlayerInteracting - 1;
			wallLockPlayerInteracting = 0;
			shotByArrow = true;
			interacted = true;
			if ( player >= MAXPLAYERS )
			{
				player = -1;
			}
		}

		Entity* monsterInteracting = nullptr;
		for ( int i = 0; i < MAXPLAYERS; i++ )
		{
			if ( (client_selected[i] == this || selectedEntity[i] == this) )
			{
				if ( inrange[i] )
				{
					if ( players[i] && players[i]->entity )
					{
						player = i;
						interacted = true;
					}
				}
			}
			if ( this->isInteractWithMonster() )
			{
				monsterInteracting = uidToEntity(this->interactedByMonster);
				interacted = true;
				this->clearMonsterInteract();
			}
		}

		if ( interacted )
		{
			if ( wallLockState == 0 )
			{
				wallLockState = 1;
				updateNeighbors = true;
				if ( wallLockTimer > 0 )
				{
					wallLockPower = wallLockTimer; // countdown
					serverUpdateEntitySkill(this, 8);
				}
				else
				{
					// perma on
					wallLockPower = -1;
				}
				serverUpdateEntitySkill(this, 0);
				playSoundEntity(this, 248, 64);
				playSoundEntity(this, 56, 64);
				if ( monsterInteracting )
				{
					if ( monsterInteracting->getMonsterTypeFromSprite() == GYROBOT )
					{
						Entity* leader = monsterInteracting->monsterAllyGetPlayerLeader();
						if ( leader )
						{
							achievementObserver.playerAchievements[monsterInteracting->monsterAllyIndex].checkPathBetweenObjects(leader, this, AchievementObserver::BARONY_ACH_LEVITANT_LACKEY);
						}
					}
					Compendium_t::Events_t::eventUpdateWorld(monsterInteracting->monsterAllyIndex, Compendium_t::CPDM_BUTTON_FOLLOWER_PRESSED, "button", 1);
				}
				else
				{
					if ( shotByArrow )
					{
						messagePlayer(player, MESSAGE_INTERACTION, Language::get(6382));
						Compendium_t::Events_t::eventUpdateWorld(player, Compendium_t::CPDM_BUTTON_SHOT, "button", 1);
					}
					else
					{
						messagePlayer(player, MESSAGE_INTERACTION, Language::get(6381));
						Compendium_t::Events_t::eventUpdateWorld(player, Compendium_t::CPDM_BUTTON_PRESSED, "button", 1);
					}
				}
			}
			else
			{
				messagePlayer(player, MESSAGE_INTERACTION, Language::get(6380));
			}
		}
	}

	if ( key )
	{
		real_t& inset = key->fskill[0];

		if ( wallLockState == 0 )
		{
			inset = std::min(0.25, inset + 0.025);
		}
		else if ( wallLockState == 1 )
		{
			inset -= std::max(0.01, inset / 10.0);
			inset = std::max(0.0, inset);
		}

		key->focalz = *cvar_wall_button_key_z;

		real_t travel = std::max(0.05, 2.0 * inset);
		key->x = this->x + travel * cos(this->yaw);
		key->y = this->y + travel * sin(this->yaw);
	}

	if ( multiplayer != CLIENT )
	{
		int tx = x / 16;
		int ty = y / 16;
		list_t* neighbors = nullptr;
		bool power_to_neighbors = wallLockInvertPower ? wallLockPower == 0 : wallLockPower != 0;
		// comment out power_to_neighbors if we dont want this running all the time
		// running all the time matches switch behavior so that 1 thing toggling doesnt shut the network
		// if multiple active mechanisms are also powering it
		if ( updateNeighbors || power_to_neighbors )
		{
			switch ( wallLockDir )
			{
			case 0: // west
				getPowerablesOnTile(tx - 1, ty, &neighbors);
				break;
			case 1: // south
				getPowerablesOnTile(tx, ty - 1, &neighbors);
				break;
			case 2: // east
				getPowerablesOnTile(tx + 1, ty, &neighbors);
				break;
			case 3: // north
				getPowerablesOnTile(tx, ty + 1, &neighbors);
				break;
			}
			if ( neighbors != nullptr )
			{
				node_t* node = nullptr;
				for ( node = neighbors->first; node != nullptr; node = node->next )
				{
					if ( node->element )
					{
						Entity* powerable = (Entity*)(node->element);

						if ( powerable )
						{
							if ( powerable->behavior == actCircuit )
							{
								(power_to_neighbors) ? powerable->circuitPowerOn() : powerable->circuitPowerOff();
							}
							else
							{
								if ( powerable->behavior == &::actSignalTimer )
								{
									switch ( powerable->signalInputDirection )
									{
									case 0: // west
										if ( static_cast<int>(this->x / 16) == static_cast<int>((powerable->x / 16) - 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									case 1: // south
										if ( static_cast<int>(this->y / 16) == static_cast<int>((powerable->y / 16) - 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									case 2: // east
										if ( static_cast<int>(this->x / 16) == static_cast<int>((powerable->x / 16) + 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									case 3: // north
										if ( static_cast<int>(this->y / 16) == static_cast<int>((powerable->y / 16) + 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									default:
										break;
									}
								}
								else if ( powerable->behavior == &::actSignalGateAND )
								{
									int x1 = static_cast<int>(this->x / 16);
									int y1 = static_cast<int>(this->y / 16);
									//messagePlayer(0, "%d, %d, %d, %d", x1, x2, y1, y2);
									signalGateANDOnReceive(*powerable, power_to_neighbors, x1, y1);
								}
								else
								{
									(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
								}
							}
						}
					}
				}
				list_FreeAll(neighbors); //Free the list.
				free(neighbors);
			}
		}
	}
}

void actWallLock(Entity* my)
{
	if ( !my )
	{
		return;
	}

	my->actWallLock();
}

void Entity::actWallLock()
{
	if ( this->ticks == 1 )
	{
		createWorldUITooltip();
	}
	node_t* nextnode = nullptr;
	Entity* key = nullptr;
	std::vector<Entity*> additionalKeys;
	for ( node_t* node = this->children.first; node != nullptr; node = nextnode )
	{
		nextnode = node->next;
		if ( node->element != nullptr )
		{
			if ( !key )
			{
				key = (Entity*)node->element;
			}
			else
			{
				additionalKeys.push_back((Entity*)node->element);
			}
		}
	}

	// check wall behind me. (e.g mined or destroyed then remove lock)
	int checkx = x + (wallLockDir == 0 ? -8 : (wallLockDir == 2 ? 8 : 0));
	int checky = y + (wallLockDir == 1 ? -8 : (wallLockDir == 3 ? 8 : 0));
	checkx = checkx >> 4;
	checky = checky >> 4;
	if ( !map.tiles[OBSTACLELAYER + checky * MAPLAYERS + checkx * MAPLAYERS * map.height] )
	{
		if ( key )
		{
			list_RemoveNode(key->mynode);
		}
		for ( auto keys : additionalKeys )
		{
			list_RemoveNode(keys->mynode);
		}
		list_RemoveNode(mynode);
		return;
	}

	if ( wallLockMaterial == 8 )
	{
		if ( wallLockBulletinState == 0 && gameStatistics[STATISTICS_BACKROOMS_KEYS] != 0 && wallLockState == LOCK_NO_KEY )
		{
			wallLockBulletinState = gameStatistics[STATISTICS_BACKROOMS_KEYS];
		}
		else if ( gameStatistics[STATISTICS_BACKROOMS_KEYS] > wallLockBulletinState )
		{
			if ( wallLockState == LOCK_KEY_ACTIVE )
			{
				wallLockBulletinState = gameStatistics[STATISTICS_BACKROOMS_KEYS];
			}
		}

		wallLockBulletinState = std::min(6, wallLockBulletinState);

		if ( this->ticks == TICKS_PER_SECOND )
		{
			if ( multiplayer != CLIENT )
			{
				for ( int i = 0; i < MAXPLAYERS; ++i )
				{
					serverUpdatePlayerGameplayStats(i, STATISTICS_BACKROOMS_KEYS, gameStatistics[STATISTICS_BACKROOMS_KEYS]);
				}
			}
		}

		/*if ( keystatus[SDLK_g] )
		{
			keystatus[SDLK_g] = 0;
			++gameStatistics[STATISTICS_BACKROOMS_KEYS];
			if ( gameStatistics[STATISTICS_BACKROOMS_KEYS] >= 7 )
			{
				gameStatistics[STATISTICS_BACKROOMS_KEYS] = 0;
			}
		}*/

		int index = -1;
		bool previousAnim = false;
		for ( auto key : additionalKeys )
		{
			++index;

			real_t forward = 0.0;
			real_t side = 0.0;
			real_t up = 0.0;
			switch ( index )
			{
			case 0:
			default:
				forward = 0.0;
				side = 3.0;
				up = -4;
				break;
			case 1:
				forward = 0.0;
				side = 1;
				up = -3.5;
				break;
			case 2:
				forward = 0.0;
				side = -2.5;
				up = -2;
				break;
			case 3:
				forward = 0.0;
				side = -2.0;
				up = -4.5;
				break;
			case 4:
				forward = 0.25;
				side = 4.0;
				up = -0.75;
				break;
			case 5:
				forward = 0.5;
				side = -2.5;
				up = 0.5;
				break;
			}
			key->x = x + forward * cos(yaw) + side * cos(yaw + PI / 2);
			key->y = y + forward * sin(yaw) + side * sin(yaw + PI / 2);
			key->z = z + up;

			const real_t squishRate = 6.f;
			real_t squishFactor = 0.3f;
			real_t& squishAngle = key->fskill[0];
			real_t& spawnAnim = key->fskill[2];

			if ( key->flags[INVISIBLE] && wallLockBulletinState >= (index + 1) && !previousAnim && spawnAnim <= 0.0 )
			{
				spawnAnim = 0.01;
			}

			if ( spawnAnim > 0.0 )
			{
				spawnAnim = std::max(0.0, spawnAnim - 0.025);
				if ( spawnAnim <= 0.0 )
				{
					key->flags[INVISIBLE] = false;
					squishAngle = 0.75;
					playSoundEntityLocal(key, 612 + local_rng.rand() % 3, 32);
				}
			}
			
			if ( squishAngle < 0.0 )
			{
				squishFactor *= std::max(0.0, (1.0 + squishAngle));
			}
			const real_t inc = squishRate * (PI / TICKS_PER_SECOND);

			real_t& keySquish = key->fskill[1];
			keySquish = squishAngle * 2 * PI;
			const real_t squish = sin(keySquish) * squishFactor;
			squishAngle -= squishRate * (0.5 / TICKS_PER_SECOND);

			squishAngle = std::max(squishAngle, -1.0);
			if ( squishAngle > -1.0 || spawnAnim > 0.0 )
			{
				previousAnim = true;
			}

			key->scalex = 1.0 - squish;
			key->scaley = 1.0 - squish;
			key->scalez = 1.0 + squish;
		}
	}

	static ConsoleVariable<float> cvar_wall_lock_key_z("/wall_lock_key_z", 0.5);
	static ConsoleVariable<float> cvar_wall_lock_key_scale("/wall_lock_key_scale", 0.9);
	const real_t scaleDown = 1.0 - *cvar_wall_lock_key_scale;

	if ( wallLockClientInteractDelay > 0 )
	{
		--wallLockClientInteractDelay;
		if ( multiplayer != CLIENT )
		{
			if ( wallLockClientInteractDelay == 0 )
			{
				wallLockPlayerInteracting = 0;
			}
		}
	}

	bool updateNeighbors = false;
	if ( multiplayer != CLIENT )
	{
		if ( !wallLockInit )
		{
			wallLockInit = 1;
			wallLockPickHealth = 50;
			wallLockPreventLockpickExploit = 0;

			if ( wallLockMaterial == 8 && wallLockBulletinState >= 6 )
			{
				wallLockInvertPower = 1;
			}
			if ( wallLockInvertPower != 0 )
			{
				updateNeighbors = true; // once off power the neighbours since needs an external kick
			}
		}

		if ( wallLockPower == 2 || wallLockPower == 3 )
		{
			// overridden by skeleton key
			wallLockPower -= 2;
			updateNeighbors = true;
		}

		for ( int i = 0; i < MAXPLAYERS; i++ )
		{
			if ( (client_selected[i] == this || selectedEntity[i] == this) )
			{
				if ( inrange[i] )
				{
					if ( players[i] && players[i]->entity )
					{
						if ( wallLockState == LOCK_NO_KEY && !(wallLockMaterial == 8 && wallLockBulletinState >= 6) )
						{
							if ( !players[i]->isLocalPlayer() )
							{
								if ( wallLockPower == 1 )
								{
									if ( wallLockMaterial != 8 )
									{
										// already been lockpicked
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(6430), Language::get(wallLockMaterial == 8 ? 7550 : (6383 + wallLockMaterial)));
										playSoundEntity(this, 152, 64);
									}
								}
								else if ( wallLockPlayerInteracting == players[i]->entity->getUID() )
								{
									// chosen one, allow them to unlock the door.
									wallLockClientInteractDelay = TICKS_PER_SECOND * 10;

									strcpy((char*)net_packet->data, "LKEY");
									net_packet->data[4] = i;
									SDLNet_Write32(getUID(), &net_packet->data[5]);
									net_packet->len = 9;
									net_packet->address.host = net_clients[i - 1].host;
									net_packet->address.port = net_clients[i - 1].port;
									sendPacketSafe(net_sock, -1, net_packet, i - 1);
								}
								else if ( wallLockPlayerInteracting != 0 )
								{
									if ( wallLockMaterial == 8 )
									{
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(7575));
									}
									else
									{
										// someone else is using that
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(6377), Language::get(wallLockMaterial == 8 ? 7550 : (6383 + wallLockMaterial)));
									}
								}
								else
								{
									// no matching key
									messagePlayer(i, MESSAGE_INTERACTION, Language::get(6379), Language::get(wallLockMaterial == 8 ? 7550 : (6383 + wallLockMaterial)));
									playSoundEntity(this, 152, 64);
								}
							}
							else // local player
							{
								if ( wallLockPower == 1 )
								{
									if ( wallLockMaterial != 8 )
									{
										// already been lockpicked
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(6430), Language::get(wallLockMaterial == 8 ? 7550 : (6383 + wallLockMaterial)));
										playSoundEntity(this, 152, 64);
									}
								}
								else if ( wallLockPlayerInteracting != 0 )
								{
									// someone else is using that
									if ( wallLockPlayerInteracting != players[i]->entity->getUID() )
									{
										if ( wallLockMaterial == 8 )
										{
											messagePlayer(i, MESSAGE_INTERACTION, Language::get(7575));
										}
										else
										{
											messagePlayer(i, MESSAGE_INTERACTION, Language::get(6377), Language::get(wallLockMaterial == 8 ? 7550 : (6383 + wallLockMaterial)));
										}
									}
								}
								else
								{
									if ( Item* foundWallLockKey = players[i]->inventoryUI.hasKeyForWallLock(*this) )
									{
										Compendium_t::Events_t::eventUpdateWorld(i, Compendium_t::CPDM_KEYLOCK_UNLOCKED_KEY, "wall locks", 1);
										Compendium_t::Events_t::eventUpdate(i, Compendium_t::CPDM_KEYLOCK_UNLOCKED_KEY, foundWallLockKey->type, 1);
										if ( foundWallLockKey->type == KEY_IRON )
										{
											Compendium_t::Events_t::eventUpdateWorld(i, Compendium_t::CPDM_KEYLOCK_UNLOCKED_KEY_IRON, "wall locks", 1);
										}
										else if ( foundWallLockKey->type == KEY_SILVER )
										{
											Compendium_t::Events_t::eventUpdateWorld(i, Compendium_t::CPDM_KEYLOCK_UNLOCKED_KEY_SILVER, "wall locks", 1);
											steamStatisticUpdate(STEAM_STAT_PREMIUM_LOOTBOX, STEAM_STAT_INT, 1);
										}
										else if ( foundWallLockKey->type == KEY_GOLD )
										{
											Compendium_t::Events_t::eventUpdateWorld(i, Compendium_t::CPDM_KEYLOCK_UNLOCKED_KEY_GOLD, "wall locks", 1);
											steamStatisticUpdate(STEAM_STAT_PREMIUM_LOOTBOX, STEAM_STAT_INT, 1);
										}
										else if ( foundWallLockKey->type == KEY_BRONZE )
										{
											Compendium_t::Events_t::eventUpdateWorld(i, Compendium_t::CPDM_KEYLOCK_UNLOCKED_KEY_BRONZE, "wall locks", 1);
											steamStatisticUpdate(STEAM_STAT_PREMIUM_LOOTBOX, STEAM_STAT_INT, 1);
										}

										if ( wallLockMaterial == 8 ) // void
										{
											messagePlayerColor(i, MESSAGE_INTERACTION, makeColorRGB(0, 255, 0), Language::get(7567));
										}
										else
										{
											messagePlayer(i, MESSAGE_INTERACTION, Language::get(6378), foundWallLockKey->getName());
										}
										consumeItem(foundWallLockKey, i);
										wallLockState = LOCK_KEY_START;
										serverUpdateEntitySkill(this, 0);

										if ( wallLockMaterial == 8 ) // void
										{
											int val = gameStatistics[STATISTICS_BACKROOMS_KEYS] + 1;
											for ( int i = 0; i < MAXPLAYERS; ++i )
											{
												serverUpdatePlayerGameplayStats(i, STATISTICS_BACKROOMS_KEYS, val);
											}
										}
									}
									else
									{
										if ( wallLockMaterial == 8 )
										{
											messagePlayer(i, MESSAGE_INTERACTION, Language::get(7565));
										}
										else
										{
											// no matching key
											messagePlayer(i, MESSAGE_INTERACTION, Language::get(6379), Language::get(wallLockMaterial == 8 ? 7550 : (6383 + wallLockMaterial)));
											playSoundEntity(this, 152, 64);
										}
									}
								}
							}
						}
						else
						{
							if ( wallLockMaterial == 8 )
							{
								if ( key )
								{
									auto keyChatter = ((key->skill[3]) >> (i * 8)) & 0xFF;
									int line = wallLockBulletinState - keyChatter;
									if ( line == 1 )
									{
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(7569));
									}
									else if ( line == 2 )
									{
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(7570));
									}
									else if ( line == 3 )
									{
										std::time_t timeNow = getTime();
										struct tm* localTimeNow = nullptr;
										localTimeNow = std::localtime(&timeNow);
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(7571),
											localTimeNow->tm_year + 1900, localTimeNow->tm_mon + 1, localTimeNow->tm_mday);
									}
									else if ( line == 4 )
									{
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(7572));
									}
									else if ( line == 5 )
									{
										int numplayers = 0;
										for ( int i = 0; i < MAXPLAYERS; ++i )
										{
											if ( !client_disconnected[i] )
											{
												++numplayers;
											}
										}
										if ( numplayers )
										{
											int player = local_rng.rand() % numplayers;
											messagePlayer(i, MESSAGE_INTERACTION, Language::get(7573), stats[player]->name);
										}
									}
									else if ( line == 6 )
									{
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(7574));
									}
									else
									{
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(7568));
									}
									++keyChatter;
									if ( keyChatter >= wallLockBulletinState )
									{
										keyChatter = 0;
									}
									key->skill[3] &= ~(0xFF << (i * 8));
									key->skill[3] |= (keyChatter & 0xFF) << (i * 8);
								}
							}
							else if ( wallLockState == LOCK_KEY_ACTIVE || wallLockState == LOCK_KEY_INACTIVE )
							{
								if ( wallLockState == LOCK_KEY_ACTIVE )
								{
									if ( wallLockTurnable != 0 )
									{
										playSoundEntity(this, 57, 64);
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(6374), Language::get(wallLockMaterial == 8 ? 7550 : (6383 + wallLockMaterial)));
										wallLockState = LOCK_KEY_INACTIVE_START;
										serverUpdateEntitySkill(this, 0);
										break;
									}
									else
									{
										messagePlayer(i, MESSAGE_INTERACTION, Language::get(6376), Language::get(wallLockMaterial == 8 ? 7550 : (6383 + wallLockMaterial)));
										playSoundEntity(this, 92, 64);
										break;
									}
								}
								else if ( wallLockState == LOCK_KEY_INACTIVE )
								{
									messagePlayer(i, MESSAGE_INTERACTION, Language::get(6375), Language::get(wallLockMaterial == 8 ? 7550 : (6383 + wallLockMaterial)));
									playSoundEntity(this, 56, 64);
									wallLockState = LOCK_KEY_ACTIVE_START;
									serverUpdateEntitySkill(this, 0);
									break;
								}
							}
							else
							{
								messagePlayer(i, MESSAGE_INTERACTION, Language::get(6377), Language::get(wallLockMaterial == 8 ? 7550 : (6383 + wallLockMaterial)));
							}
						}
					}
				}
			}
		}
	}

	if ( key )
	{
		real_t& inset = key->fskill[0];

		bool voidKey = key->sprite == 2726;
		if ( wallLockState == LOCK_NO_KEY )
		{
			key->flags[INVISIBLE] = true;
		}
		else
		{
			key->flags[INVISIBLE] = false;
		}

		if ( wallLockState == LOCK_KEY_START )
		{
			if ( voidKey )
			{
				playSoundEntityLocal(this, 902, 128);
			}
			else
			{
				playSoundEntityLocal(this, 702 + local_rng.rand() % 5, 128);
			}
			wallLockState = LOCK_KEY_ENTER;
			key->roll = 0.0;
			if ( voidKey )
			{
				inset = 2.0;
			}
			else
			{
				inset = 1.0;
			}
			fskill[0] = 0.0;
		}
		else if ( wallLockState == LOCK_KEY_ENTER )
		{
			fskill[0] = 0.0;
			if ( voidKey )
			{
				if ( inset >= 1.0 )
				{
					inset -= 0.025;
				}
				else
				{
					real_t prev = inset;
					inset -= std::max(0.01, inset / 20.0);
					if ( prev >= 0.25 && inset < 0.25 )
					{
						playSoundEntityLocal(this, 894, 128);
					}
				}
			}
			else
			{
				inset -= std::max(0.01, inset / 10.0);
			}
			if ( inset <= 0.001 )
			{
				inset = 0.0;
				wallLockState = LOCK_KEY_ACTIVE_START;
				if ( voidKey )
				{
					playSoundEntityLocal(this, 893, 128);
				}
				else
				{
					playSoundEntityLocal(this, 56, 64);
				}
			}

		}
		else if ( wallLockState == LOCK_KEY_ACTIVE_START )
		{
			fskill[0] = 0.0;
			wallLockState = LOCK_KEY_ACTIVE;
		}
		else if ( wallLockState == LOCK_KEY_ACTIVE )
		{
			// active
			fskill[0] = std::min(PI / 2, fskill[0] + 0.1);
			inset = std::max(0.0, inset - 0.025);

			if ( multiplayer != CLIENT )
			{
				if ( !wallLockPower )
				{
					wallLockPower = 1;
					updateNeighbors = true;
				}
			}
		}
		else if ( wallLockState == LOCK_KEY_INACTIVE_START )
		{
			fskill[0] = PI / 2;
			wallLockState = LOCK_KEY_INACTIVE;
		}
		else if ( wallLockState == LOCK_KEY_INACTIVE )
		{
			// inactive
			fskill[0] = std::max(0.0, fskill[0] - 0.1);
			inset = std::min(0.25, inset + 0.025);
			if ( multiplayer != CLIENT )
			{
				if ( wallLockPower )
				{
					wallLockPower = 0;
					updateNeighbors = true;
				}
			}
		}

		key->roll = (3 * PI / 2) * sin(fskill[0]);

		key->scalex = *cvar_wall_lock_key_scale;
		key->scaley = *cvar_wall_lock_key_scale;
		key->scalez = *cvar_wall_lock_key_scale;
		key->focalz = *cvar_wall_lock_key_z;
		if ( key->sprite == 1590 ) // machine
		{
			key->focalz -= 0.5;
		}
		key->focalz -= scaleDown / 2;

		real_t travel = 0.95 + 1.5 * inset;
		if ( voidKey )
		{
			travel = 2.0 * (0.95 + 1.5 * inset);
			if ( inset >= 1.0 )
			{
				travel += inset - 1.0;
			}
			travel += 2.0;
			travel -= 4.0 * sin(fskill[0]);
			key->roll += key->fskill[1];
			key->fskill[1] += 0.05 + inset * 0.2;
			real_t scale = std::min(1.0, 1.0 - (inset - 1.0));
			scale *= cos(fskill[0]);
			key->scalex = scale;
			key->scaley = scale;
			key->scalez = scale;
			//key->focalz += scale / 2;
		}

		key->x = this->x + travel * cos(this->yaw);
		key->y = this->y + travel * sin(this->yaw);

		if ( voidKey )
		{
			key->z = this->z - 3.5;
			if ( wallLockState == LOCK_KEY_START
				|| wallLockState == LOCK_KEY_ENTER )
			{
				if ( Entity* fx = spawnMagicParticleCustom(key, 2374, 0.15, 1.0) )
				{
					fx->roll = 0.0;
					fx->pitch = PI / 2;
					fx->x -= 2.0 * cos(key->yaw);
					fx->y -= 2.0 * sin(key->yaw);
					fx->vel_x = 0.5 * cos(key->yaw);
					fx->vel_y = 0.5 * sin(key->yaw);
					fx->scalex *= key->scalex;
					fx->scaley *= key->scaley;
					fx->scalez *= key->scalez;
				}
			}
			else if ( wallLockState == LOCK_KEY_ACTIVE_START )
			{
				createParticleFociDark(this, SPELL_NONE, false);
				for ( int i = 0; i < 2; ++i )
				{
					if ( Entity* fx = createParticleAOEIndicator(key, key->x, key->y, key->z, TICKS_PER_SECOND + 20, 16) )
					{
						fx->x += -3.0 * cos(yaw);
						fx->y += -3.0 * sin(yaw);
						fx->pitch = PI / 2;
						fx->scalex = 0.5;
						fx->scaley = 0.5;
						fx->z -= 7.5;
						fx->yaw = yaw;
						fx->yaw += i * PI;
						fx->actSpriteFollowUID = 0;
						fx->actSpriteCheckParentExists = 0;

						if ( auto indicator = AOEIndicators_t::getIndicator(fx->skill[10]) )
						{
							//indicator->arc = PI / 2;
							indicator->indicatorColor = makeColorRGB(132, 47, 241);
							//indicator->cacheType = AOEIndicators_t::CACHE_STAREMASTER_STARE;
							indicator->loop = false;
							indicator->gradient = 4;
							indicator->framesPerTick = 2;
							indicator->ticksPerUpdate = 1;
							indicator->delayTicks = 0;
							indicator->expireAlphaRate = 0.97;
						}
					}
				}
			}
		}
	}

	if ( multiplayer != CLIENT )
	{
		int tx = x / 16;
		int ty = y / 16;
		list_t* neighbors = nullptr;
		bool power_to_neighbors = wallLockInvertPower ? wallLockPower == 0 : wallLockPower != 0;
		// comment out power_to_neighbors if we dont want this running all the time
		// running all the time matches switch behavior so that 1 thing toggling doesnt shut the network
		// if multiple active mechanisms are also powering it

		if ( wallLockMaterial == 8 && gameStatistics[STATISTICS_BACKROOMS_KEYS] < 6 )
		{
			updateNeighbors = false;
			power_to_neighbors = false;
		}

		if ( updateNeighbors || power_to_neighbors ) 
		{
			switch ( wallLockDir )
			{
			case 0: // west
				getPowerablesOnTile(tx - 1, ty, &neighbors);
				break;
			case 1: // south
				getPowerablesOnTile(tx, ty - 1, &neighbors);
				break;
			case 2: // east
				getPowerablesOnTile(tx + 1, ty, &neighbors);
				break;
			case 3: // north
				getPowerablesOnTile(tx, ty + 1, &neighbors);
				break;
			}
			if ( neighbors != nullptr )
			{
				node_t* node = nullptr;
				for ( node = neighbors->first; node != nullptr; node = node->next )
				{
					if ( node->element )
					{
						Entity* powerable = (Entity*)(node->element);

						if ( powerable )
						{
							if ( powerable->behavior == actCircuit )
							{
								(power_to_neighbors) ? powerable->circuitPowerOn() : powerable->circuitPowerOff();
							}
							else
							{
								if ( powerable->behavior == &::actSignalTimer )
								{
									switch ( powerable->signalInputDirection )
									{
									case 0: // west
										if ( static_cast<int>(this->x / 16) == static_cast<int>((powerable->x / 16) - 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									case 1: // south
										if ( static_cast<int>(this->y / 16) == static_cast<int>((powerable->y / 16) - 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									case 2: // east
										if ( static_cast<int>(this->x / 16) == static_cast<int>((powerable->x / 16) + 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									case 3: // north
										if ( static_cast<int>(this->y / 16) == static_cast<int>((powerable->y / 16) + 1) )
										{
											(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
										}
										break;
									default:
										break;
									}
								}
								else if ( powerable->behavior == &::actSignalGateAND )
								{
									int x1 = static_cast<int>(this->x / 16);
									int y1 = static_cast<int>(this->y / 16);
									//messagePlayer(0, "%d, %d, %d, %d", x1, x2, y1, y2);
									signalGateANDOnReceive(*powerable, power_to_neighbors, x1, y1);
								}
								else
								{
									(power_to_neighbors) ? powerable->mechanismPowerOn() : powerable->mechanismPowerOff();
								}
							}
						}
					}
				}
				list_FreeAll(neighbors); //Free the list.
				free(neighbors);
			}
		}
	}
}

void actWind(Entity* my)
{
	if ( !my )
	{
		return;
	}

	my->actWind();
}

static ConsoleVariable<float> cvar_map_tile_wind("/map_tile_wind", 1.0);

bool entityInsideWind(Entity* entity1, Entity* wind)
{
	if ( !entity1 || !wind ) { return false; }
	real_t startx = wind->x;
	real_t starty = wind->y;
	int numTiles = wind->actWindTileBonusLength;
	bool result = false;
	while ( numTiles >= 0 )
	{
		int map_x = wind->x / 16;
		int map_y = wind->y / 16;
		if ( map_x > 0 && map_x < map.width - 1 && map_y > 0 && map_y < map.height - 1 )
		{
			if ( map.tiles[OBSTACLELAYER + map_y * MAPLAYERS + map_x * MAPLAYERS * map.height] )
			{
				break; // no blow through walls
			}
			if ( entityInsideEntity(entity1, wind) )
			{
				result = true;
				break;
			}
		}
		--numTiles;
		wind->x += 16.0 * cos(wind->yaw);
		wind->y += 16.0 * sin(wind->yaw);
	}

	wind->x = startx;
	wind->y = starty;
	return result;
}

void Entity::mapTileWindMove()
{
	if ( map.tileWind.size() > 0 && behavior == &actPlayer && players[skill[2]]->isLocalPlayer() )
	{
		static std::pair<int, Uint32> lastEffectedIndex[MAXPLAYERS];
		int ox = (static_cast<int>(x) >> 4);
		int oy = (static_cast<int>(y) >> 4);
		const real_t radius = 6.0;
		int mapIndex = oy * MAPLAYERS + ox * MAPLAYERS * map.height;
		for ( int iy = oy - 1; iy <= oy + 1; ++iy )
		{
			for ( int ix = ox - 1; ix <= ox + 1; ++ix )
			{
				auto find = map.tileWind.find(mapIndex);
				if ( find != map.tileWind.end() )
				{
					real_t testx = ix * 16.0 + 8.0;
					real_t testy = iy * 16.0 + 8.0;
					if ( x + sizex > testx - radius )
					{
						if ( x - sizex < testx + radius )
						{
							if ( y + sizey > testy - radius )
							{
								if ( y - sizey < testy + radius )
								{
									if ( players[skill[2]]->isLocalPlayer() )
									{
										real_t dirx = creatureWindVelocity * cos(creatureWindDir);
										real_t diry = creatureWindVelocity * sin(creatureWindDir);
										creatureWindVelocity = *cvar_map_tile_wind * 0.5;
										real_t dir = find->second * PI / 4;
										dirx += cos(dir);
										diry += sin(dir);
										creatureWindDir = atan2(diry, dirx);
									}

									if ( !strcmp(map.filename, "void.lmp") )
									{
										if ( lastEffectedIndex[skill[2]].first == mapIndex
											&& ((::ticks - lastEffectedIndex[skill[2]].second) < 5 * TICKS_PER_SECOND) )
										{
											// skip due to recency
										}
										else if ( getStats() && !getStats()->getEffectActive(EFF_STASIS) )
										{
											if ( multiplayer == CLIENT )
											{
												strcpy((char*)net_packet->data, "VOWI");
												net_packet->data[4] = clientnum;
												net_packet->address.host = net_server.host;
												net_packet->address.port = net_server.port;
												net_packet->len = 5;
												sendPacketSafe(net_sock, -1, net_packet, 0);
											}
											else if ( players[skill[2]]->isLocalPlayer() )
											{
												Entity* spellEntity = createParticleSapCenter(this, this, 0, 2178, 2178);
												if ( spellEntity )
												{
													spellEntity->x = this->x;
													spellEntity->y = this->y;
													spellEntity->skill[0] = 25; // duration
													spellEntity->skill[7] = this->getUID();
												}
												if ( setEffect(EFF_STASIS, true, 3 * TICKS_PER_SECOND, true) )
												{
													playSoundEntityLocal(this, 166, 128);
												}
											}
											lastEffectedIndex[skill[2]].first = mapIndex;
											lastEffectedIndex[skill[2]].second = ::ticks;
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
}

void Entity::actWind()
{
	if ( actWindLifetime > 0 )
	{
		--actWindLifetime;
		if ( actWindLifetime <= 0 )
		{
			this->removeLightField();
			list_RemoveNode(this->mynode);
			return;
		}
	}

	if ( !(svFlags & SV_FLAG_CHEATS) )
	{
		*cvar_map_tile_wind = 1.0;
	}

	if ( multiplayer == CLIENT )
	{
		Entity* entity = players[clientnum]->entity;
		if ( entity )
		{
			if ( windEffectsEntity(entity) && entityInsideWind(entity, this) )
			{
				real_t dirx = entity->creatureWindVelocity * cos(entity->creatureWindDir);
				real_t diry = entity->creatureWindVelocity * sin(entity->creatureWindDir);
				entity->creatureWindVelocity = *cvar_map_tile_wind;
				dirx += cos(this->yaw);
				diry += sin(this->yaw);
				entity->creatureWindDir = atan2(diry, dirx);
			}
		}
	}
	else
	{
		int map_x = static_cast<int>(x / 16);
		int map_y = static_cast<int>(y / 16);

		std::vector<list_t*> entLists = TileEntityList.getEntitiesWithinRadius(map_x, map_y, actWindTileBonusLength + 2);
		for ( std::vector<list_t*>::iterator it = entLists.begin(); it != entLists.end(); ++it )
		{
			list_t* currentList = *it;
			for ( node_t* node = currentList->first; node != nullptr; node = node->next )
			{
				Entity* entity = (Entity*)node->element;
				if ( windEffectsEntity(entity) && entityInsideWind(entity, this) )
				{
					auto hitProps = getParticleEmitterHitProps(getUID(), entity);
					if ( !hitProps )
					{
						continue;
					}
					if ( entity->behavior != &actPlayer && entity->behavior != &actMonster )
					{
						if ( !hitProps )
						{
							continue;
						}
						if ( hitProps->hits == 0 )
						{
							if ( entity->behavior == &actArrow || entity->behavior == &actThrown || entity->behavior == &actMagicMissile )
							{
								if ( Entity* caster = uidToEntity(this->parent) )
								{
									if ( entity->behavior == &actArrow )
									{
										entity->arrowPower += getSpellDamageSecondaryFromID(actWindParticleEffect == 2 ? SPELL_VORTEX : SPELL_WINDGATE, caster, nullptr, caster);
									}
									else if ( entity->behavior == &actThrown )
									{
										entity->thrownProjectilePower += getSpellDamageSecondaryFromID(actWindParticleEffect == 2 ? SPELL_VORTEX : SPELL_WINDGATE, caster, nullptr, caster);
									}
									else if ( entity->behavior == &actMagicMissile )
									{
										entity->actmagicAdditionalDamage += getSpellDamageSecondaryFromID(actWindParticleEffect == 2 ? SPELL_VORTEX : SPELL_WINDGATE, caster, nullptr, caster);
									}

									if ( caster->behavior == &actPlayer )
									{
										players[caster->skill[2]]->mechanics.updateSustainedSpellEvent(actWindParticleEffect == 2 ? SPELL_VORTEX : SPELL_WINDGATE, 10.0, 1.0, nullptr);
									}
								}
							}
						}
						if ( hitProps->hits > 0 )
						{
							continue;
						}
					}
					else if ( hitProps->hits == 0 )
					{
						if ( Entity* caster = uidToEntity(this->parent) )
						{
							//magicOnSpellCastEvent(caster, caster, entity, actWindParticleEffect == 2 ? SPELL_VORTEX : SPELL_WINDGATE, spell_t::SPELL_LEVEL_EVENT_DEFAULT, 1);
							if ( caster->behavior == &actPlayer )
							{
								players[caster->skill[2]]->mechanics.updateSustainedSpellEvent(actWindParticleEffect == 2 ? SPELL_VORTEX : SPELL_WINDGATE, 20.0, 1.0, nullptr);
							}
						}
					}

					real_t dirx = entity->creatureWindVelocity * cos(entity->creatureWindDir);
					real_t diry = entity->creatureWindVelocity * sin(entity->creatureWindDir);
					entity->creatureWindVelocity = *cvar_map_tile_wind;
					dirx += cos(this->yaw);
					diry += sin(this->yaw);
					entity->creatureWindDir = atan2(diry, dirx);
					hitProps->hits++;
					hitProps->tick = ::ticks;
				}
			}
		}
	}

	if ( actWindParticleEffect == 1 )
	{
		real_t eff_x = static_cast<int>(x / 16) * 16.0 + 8.0;
		real_t eff_y = static_cast<int>(y / 16) * 16.0 + 8.0;

		if ( ticks % 10 == 0 )
		{
			Entity* fx = newEntity(982, 1, map.entities, nullptr);
			fx->x = eff_x - 8.0 * cos(yaw) + (-4.0 + local_rng.rand() % 9) * cos(yaw + PI / 2);
			fx->y = eff_y - 8.0 * sin(yaw) + (-4.0 + local_rng.rand() % 9) * sin(yaw + PI / 2);
			fx->z = 4.0 - local_rng.rand() % 9;
			fx->vel_x = 1.5 * cos(yaw);
			fx->vel_y = 1.5 * sin(yaw);
			fx->scalex = 0.5;
			fx->scaley = fx->scalex;
			fx->scalez = fx->scalex;
			fx->yaw = yaw;
			fx->parent = getUID();
			fx->behavior = &actMagiclightMoving;
			fx->skill[0] = std::max(20, (1 + actWindTileBonusLength) * 10);
			fx->skill[3] = 1;
			fx->flags[NOUPDATE] = true;
			fx->flags[PASSABLE] = true;
			fx->flags[UNCLICKABLE] = true;
			//fx->flags[NOCLIP_WALLS] = true;
			fx->flags[INVISIBLE] = true;
			fx->flags[INVISIBLE_DITHER] = true;
			if ( multiplayer != CLIENT )
			{
				entity_uids--;
			}
			fx->setUID(-3);
		}
	}
	else if ( actWindParticleEffect == 2 )
	{
		if ( !this->light )
		{
			this->light = addLight(x / 16, y / 16, "magic_wind_blue");
		}

		real_t eff_x = x;
		real_t eff_y = y;

		if ( ticks % 10 == 0 )
		{
			Entity* fx = newEntity(2632, 1, map.entities, nullptr);
			fx->x = eff_x - 8.0 * cos(yaw) + (-4.0 + local_rng.rand() % 9) * cos(yaw + PI / 2);
			fx->y = eff_y - 8.0 * sin(yaw) + (-4.0 + local_rng.rand() % 9) * sin(yaw + PI / 2);
			fx->z = 4.0 - local_rng.rand() % 9;
			fx->vel_x = 1.5 * cos(yaw);
			fx->vel_y = 1.5 * sin(yaw);
			fx->scalex = 0.5;
			fx->scaley = fx->scalex;
			fx->scalez = fx->scalex;
			fx->yaw = yaw;
			fx->parent = getUID();
			fx->behavior = &actMagiclightMoving;
			fx->skill[0] = std::max(20, (1 + actWindTileBonusLength) * 10);
			fx->skill[1] = 1; // lighting
			fx->skill[3] = 1;
			fx->flags[NOUPDATE] = true;
			fx->flags[PASSABLE] = true;
			fx->flags[UNCLICKABLE] = true;
			//fx->flags[NOCLIP_WALLS] = true;
			fx->flags[INVISIBLE] = true;
			fx->flags[INVISIBLE_DITHER] = true;
			if ( multiplayer != CLIENT )
			{
				entity_uids--;
			}
			fx->setUID(-3);
		}
	}
}

int getSawTrapBonusSpellPower(Entity* my, int spellID)
{
	if ( !my ) { return 0; }

	if ( spellID == SPELL_FIRE_WALL )
	{
		int powerBonusPercent = 100;
		if ( gameModeManager.currentSession.challengeRun.isActive(GameModeManager_t::CurrentSession_t::ChallengeRun_t::CHEVENT_STRONG_TRAPS) )
		{
			powerBonusPercent *= 2;
		}
		return powerBonusPercent;
	}
	else if ( spellID == SPELL_SAW_TRAP_BLADE )
	{
		if ( gameModeManager.currentSession.challengeRun.isActive(GameModeManager_t::CurrentSession_t::ChallengeRun_t::CHEVENT_STRONG_TRAPS) )
		{
			return 100;
		}
	}

	return 0;
}

void sawTrapOnDestroy(Entity* my)
{
	if ( !my ) { return; }

	if ( (my->actTrapSabotaged & (1 << 31)) )
	{
		return;
	}

	my->actTrapSabotaged |= (1 << 31);

	if ( multiplayer != CLIENT )
	{
		if ( my->sawtrapType == Entity::SAWTRAP_EXIT_WALL )
		{
			auto entLists = TileEntityList.getEntitiesWithinRadius(my->x / 16, my->y / 16, 0);
			for ( std::vector<list_t*>::iterator it = entLists.begin(); it != entLists.end(); ++it )
			{
				list_t* currentList = *it;
				for ( node_t* node = currentList->first; node != nullptr; node = node->next )
				{
					if ( Entity* entity = (Entity*)node->element )
					{
						if ( static_cast<int>(entity->x / 16) == static_cast<int>(my->x / 16)
							&& static_cast<int>(entity->y / 16) == static_cast<int>(my->y / 16) )
						{
							if ( entity->behavior == &actParticleTimer && entity->particleTimerCountdownAction == PARTICLE_TIMER_ACTION_KEEP_EXIT_WALL )
							{
								if ( entity->parent == my->getUID() )
								{
									entity->skill[0] = 20;
								}
							}
						}
					}
				}
			}
		}
	}
}

void sawTrapAmbientEffects(Entity* my)
{
	if ( !my ) { return; }

	if ( my->actTrapSabotaged > 0 )
	{
		return;
	}

	/*if ( my->sawtrapType == Entity::SAWTRAP_FIRE_WALL
		|| my->sawtrapType == Entity::SAWTRAP_BORDER_WALL
		|| my->sawtrapType == Entity::SAWTRAP_EXIT_WALL
		|| my->sawtrapType == Entity::SAWTRAP_BORDER_1X_WALL )*/
	{
		if ( my->ticks % 80 == 0 && ((local_rng.rand() % 4 == 0) || (((my->ticks % (80 * 8)) / 80) == (my->getUID() % 8))) )
		{
			int x = my->x / 16.0;
			int y = my->y / 16.0;
			bool doParticle = false;
			if ( x >= 0 && x < map.width && y >= 0 && y < map.height )
			{
				for ( int i = 0; i < MAXPLAYERS; ++i )
				{
					if ( !client_disconnected[i] && players[i]->isLocalPlayer() && cameras[i].vismap[y + x * map.height] )
					{
						doParticle = true;
						break;
					}
				}
			}

			if ( doParticle )
			{
				int sprite = 160;
				if ( my->sawtrapType == Entity::SAWTRAP_FIRE_WALL
					|| my->sawtrapType == Entity::SAWTRAP_BORDER_WALL
					|| my->sawtrapType == Entity::SAWTRAP_EXIT_WALL
					|| my->sawtrapType == Entity::SAWTRAP_BORDER_1X_WALL )
				{
					sprite = my->sawtrapType == Entity::SAWTRAP_EXIT_WALL ? 288 : 233;
				}

				if ( Entity* fx = createParticleAestheticOrbit(my, sprite, 25, PARTICLE_EFFECT_IGNITE_ORBIT) )
				{
					fx->x = my->x;
					fx->y = my->y;
					if ( my->behavior == &actSawTrapStart && my->sprite != 2680 )
					{
						fx->x -= 6.0 * cos(my->yaw);
						fx->y -= 6.0 * sin(my->yaw);
					}
					else if ( my->behavior == &actSawTrapEnd )
					{
						fx->x -= 6.0 * cos(my->yaw);
						fx->y -= 6.0 * sin(my->yaw);
					}

					fx->z = 7.5;
					fx->fskill[0] = fx->x;
					fx->fskill[1] = fx->y;
					fx->flags[SPRITE] = true;
					int dir = ((my->ticks % (80 * 4)) % 4) * 2;
					fx->fskill[2] = (dir / 8.0) * 2 * PI + PI / 8;
					fx->fskill[3] += (local_rng.rand() % 10) * PI / 10.0;
					fx->vel_z = 0.5 * (-0.1 + (local_rng.rand() % 10) * -.025);
					fx->scalex = 0.5;
					fx->scaley = fx->scalex;
					fx->scalez = fx->scalex;
					fx->actmagicOrbitDist = 0;
					fx->actmagicNoLight = 1;
				}
			}
		}
	}
}

#ifndef NDEBUG
#define DEBUG_SAW_TRAP_MAP 1
#endif
void actSawTrapStart(Entity* my)
{
	if ( !my ) { return; }

#ifdef DEBUG_SAW_TRAP_MAP
	my->setEntityShowOnMap(Entity::EntityShowMapSource::SHOW_MAP_DETECT_MONSTER_NOBLINK, 30 * TICKS_PER_SECOND);
#endif

	if ( my->actTrapSabotaged == 0 )
	{
#ifdef USE_FMOD
		if ( my->sawtrapAmbience == 0 )
		{
			my->sawtrapAmbience--;
			my->stopEntitySound();
			my->entity_sound = playSoundEntityLocal(my, 149, 64);
		}
		if ( my->entity_sound )
		{
			bool playing = false;
			my->entity_sound->isPlaying(&playing);
			if ( !playing )
			{
				my->entity_sound = nullptr;
			}
		}
#else
		my->sawtrapAmbience--;
		if ( my->sawtrapAmbience <= 0 )
		{
			my->sawtrapAmbience = TICKS_PER_SECOND * 30;
			playSoundEntityLocal(my, 149, 64);
		}
#endif
	}
	else
	{
		if ( my->actTrapSabotaged != 0 )
		{
			sawTrapOnDestroy(my);
		}

#ifdef USE_FMOD
		my->stopEntitySound();
#endif
		return;
	}

	sawTrapAmbientEffects(my);

	if ( multiplayer == CLIENT )
	{
		return;
	}

	if ( my->ticks == 1 && my->sawtrapMapGen == 0 )
	{
		std::vector<Entity*> list;
		list.push_back(my);
		int ox = my->x / 16;
		int oy = my->y / 16;
		int x = ox;
		int y = oy;
		while ( x > 0 && x < map.width - 1 && y > 0 && y < map.height - 1 )
		{
			if ( my->sawtrapDir == 0 ) { ++x; }
			if ( my->sawtrapDir == 2 ) { --x; }
			if ( my->sawtrapDir == 1 ) { ++y; }
			if ( my->sawtrapDir == 3 ) { --y; }

			bool found = false;
			bool end = false;
			auto entLists = TileEntityList.getEntitiesWithinRadius(x, y, 0);
			for ( std::vector<list_t*>::iterator it = entLists.begin(); it != entLists.end(); ++it )
			{
				list_t* currentList = *it;
				for ( node_t* node = currentList->first; node != nullptr; node = node->next )
				{
					if ( Entity* entity = (Entity*)node->element )
					{
						if ( static_cast<int>(entity->x / 16) == x
							&& static_cast<int>(entity->y / 16) == y )
						{
							if ( entity->behavior == &actSawTrapMid )
							{
								found = true;
								list.push_back(entity);
							}
							else if ( entity->behavior == &actSawTrapEnd )
							{
								found = true;
								end = true;
								list.push_back(entity);
							}
						}
					}
				}
			}

			if ( end )
			{
				break;
			}

			if ( !found )
			{
				list.clear();
				break;
			}
		}

		if ( my->sawtrapType == Entity::SAWTRAP_RAND )
		{
			my->sawtrapType = Entity::SAWTRAP_BLADE + (my->entity_rng ? (my->entity_rng)->rand() : local_rng.rand()) % 3;
		}

		if ( !list.size() )
		{
			my->sprite = 2680; // set as mid slot
			list.push_back(my);
		}

		if ( list.size() )
		{
			Entity* prev = nullptr;
			int index = 0;
			for ( auto field : list )
			{
				++index;
				field->sawtrapSignalDelay = 0 + index;
				field->sawtrapType = my->sawtrapType;
				serverUpdateEntitySkill(field, 10);
				if ( field->sawtrapType == Entity::SawTrapType::SAWTRAP_FIRE_WALL )
				{
					field->sawtrapSignalDelay = 0 + index * 10;
				}
				field->sawtrapFirst = list.front()->getUID();
				field->sawtrapLast = list.back()->getUID();
				if ( prev )
				{
					prev->sawtrapLinkNext = field->getUID();
					field->sawtrapLinkPrev = prev->getUID();
				}
				prev = field;
			}
		}
	}

	if ( my->sawtrapType == Entity::SawTrapType::SAWTRAP_EXIT_WALL )
	{
		if ( my->ticks == 1 )
		{
			for ( auto node = map.entities->first; node; node = node->next )
			{
				if ( Entity* entity = (Entity*)node->element )
				{
					if ( entity->behavior == &actColliderDecoration )
					{
						auto find = EditorEntityData_t::colliderData.find(entity->colliderDamageTypes);
						if ( find != EditorEntityData_t::colliderData.end() )
						{
							if ( find->second.name == "keep_shrine" )
							{
								if ( entity->colliderCreatedParent == 0 )
								{
									entity->colliderCreatedParent = my->getUID();
									my->parent = entity->getUID();
									break;
								}
							}
						}
					}
				}
			}
		}

		//if ( my->parent != 0 )
		{
			if ( my->parent == 0 || !uidToEntity(my->parent) )
			{
				my->actTrapSabotaged = 1;
				serverUpdateEntitySkill(my, 30);

				Entity* next = uidToEntity(my->sawtrapLinkNext);
				while ( next && next != my )
				{
					next->actTrapSabotaged = 1;
					serverUpdateEntitySkill(next, 30);
					next = uidToEntity(next->sawtrapLinkNext);
				}
				my->parent = 0;
			}
		}
	}

	if ( my->sawtrapResetDelay > 0 )
	{
		--my->sawtrapResetDelay;
	}
	else
	{
		if ( my->skill[28] == 1 )
		{
			my->sawtrapInit = 0;
		}
		else if ( my->skill[28] == 2 )
		{
			if ( my->sawtrapInit == 0 )
			{
				my->sawtrapInit = 1;
				my->sawtrapActiveTime = my->sawtrapSignalDelay;
				if ( my->sawtrapType == Entity::SAWTRAP_FIRE_WALL
					|| my->sawtrapType == Entity::SAWTRAP_BORDER_WALL
					|| my->sawtrapType == Entity::SAWTRAP_EXIT_WALL
					|| my->sawtrapType == Entity::SAWTRAP_BORDER_1X_WALL )
				{
					Uint32 delay = 5 * TICKS_PER_SECOND;
					if ( my->sawtrapType == Entity::SAWTRAP_BORDER_1X_WALL
						|| my->sawtrapType == Entity::SAWTRAP_BORDER_WALL )
					{
						delay = 8 * TICKS_PER_SECOND;
					}
					my->sawtrapResetDelay = delay;

					Entity* next = uidToEntity(my->sawtrapLinkNext);
					while ( next )
					{
						next->sawtrapResetDelay = delay;
						next->sawtrapActiveTime = next->sawtrapSignalDelay;

						if ( next->sawtrapLinkNext != 0 )
						{
							next = uidToEntity(next->sawtrapLinkNext);
						}
						else
						{
							break;
						}
					}

					CastSpellProps_t props;
					props.target_x = my->x;
					props.target_y = my->y;
					props.wallDir = my->sawtrapDir;
					props.powerBonusPercent = getSawTrapBonusSpellPower(my, SPELL_FIRE_WALL);
					castSpell(my->getUID(), getSpellFromID(SPELL_FIRE_WALL), false, true, false, &props);
				}
				else if ( my->sawtrapType == Entity::SAWTRAP_BLADE_INVERTED
					|| my->sawtrapType == Entity::SAWTRAP_BLADE
					|| my->sawtrapType == Entity::SAWTRAP_BORDER_1X_BLADE )
				{
					Uint32 delay = 2 * TICKS_PER_SECOND;
					my->sawtrapResetDelay = delay;

					Entity* parent = my;
					Entity* target = uidToEntity(my->sawtrapLast);
					if ( my->sawtrapType == Entity::SAWTRAP_BLADE_INVERTED )
					{
						parent = uidToEntity(my->sawtrapLast);
						if ( parent )
						{
							target = my;
						}
					}

					if ( parent && target )
					{
						Entity* entity = newEntity(1851, 1, map.entities, nullptr);
						entity->parent = my->getUID();
						entity->skill[0] = target->getUID();

						real_t dir = parent->yaw;
						dir = normaliseAngle2PI(dir);
						entity->x = parent->x - 4.0 * cos(dir);
						entity->y = parent->y - 4.0 * sin(dir);
						entity->z = 7.5;
						entity->yaw = dir;

						int facingDir = 0;
						if ( dir < 0.1 * PI || (dir >= 0.9 * PI && dir <= 1.1 * PI) )
						{
							if ( (dir >= 0.9 * PI && dir <= 1.1 * PI) )
							{
								facingDir = 2;
							}
							entity->sizex = 8;
							entity->sizey = 4;
						}
						else
						{
							facingDir = 3;
							if ( (dir >= 0.4 * PI && dir <= 0.6 * PI) )
							{
								facingDir = 1;
							}
							entity->sizex = 4;
							entity->sizey = 8;
						}

						auto& ox = entity->fskill[0];
						auto& oy = entity->fskill[1];
						auto& oz = entity->fskill[2];
						auto& odist = entity->fskill[3];
						ox = parent->x;
						oy = parent->y;
						oz = 0.0;
						real_t dist = entityDist(parent, target);
						odist = dist;

						entity->behavior = &actSawTrapBlade;
						entity->flags[PASSABLE] = true;
						entity->flags[UNCLICKABLE] = true;
						entity->flags[NOUPDATE] = true;
						if ( multiplayer == CLIENT )
						{
							entity->setUID(-3);
						}
						TileEntityList.addEntity(*entity);

						serverSpawnMiscParticles(parent, PARTICLE_EFFECT_SAWBLADE, 1851, target->getUID(), 0, facingDir);

						if ( my->sawtrapType == Entity::SAWTRAP_BLADE )
						{
							my->sawtrapType = Entity::SAWTRAP_BLADE_INVERTED;
						}
						else if ( my->sawtrapType == Entity::SAWTRAP_BLADE_INVERTED )
						{
							my->sawtrapType = Entity::SAWTRAP_BLADE;
						}
					}
				}
			}
		}
	}

}

void actSawTrapBlade(Entity* my)
{
	if ( !my ) { return; }

	if ( my->ticks == 1 )
	{
#ifdef USE_FMOD
		my->entity_sound = playSoundEntityLocal(my, 892, 128);
#else
		playSoundEntity(my, 892, 128);
#endif
	}

#ifdef USE_FMOD
	if ( my->entity_sound )
	{
		bool isPlaying = false;
		my->entity_sound->isPlaying(&isPlaying);
		if ( isPlaying )
		{
			FMOD_VECTOR position;
			position.x = (float)(my->x / (real_t)16.0);
			position.y = (float)(0.0);
			position.z = (float)(my->y / (real_t)16.0);
			my->entity_sound->set3DAttributes(&position, nullptr);
		}
	}
#endif

	Uint32 startTick = 25;
	Uint32 endTick = startTick + TICKS_PER_SECOND;
	real_t t = std::min(1.0, my->ticks / 15.0);
	real_t anim = t * t * (3.0f - 2.0f * t); // bezier from 0 to width as t (0-1)

	auto& ox = my->fskill[0];
	auto& oy = my->fskill[1];
	auto& oz = my->fskill[2];
	auto& odist = my->fskill[3];

	my->focalx = 0.0;
	my->focaly = 0.0;
	my->focalz = 0.5;

	my->pitch += 0.2;
	my->z = 12.0 - 4 * anim;

	bool damageFrames = true;
	if ( my->ticks >= endTick )
	{
		my->z += oz;
		oz += 0.25;

		if ( my->z >= 15.0 )
		{
			list_RemoveNode(my->mynode);
			return;
		}
	}
	else if ( my->ticks >= startTick )
	{
		damageFrames = true;
		real_t moveAnim = std::min(1.0, (my->ticks - startTick) / (real_t)(endTick - startTick));
		my->z -= 0.5 * sin(moveAnim * PI);
		my->x = ox + (odist + 4.0) * cos(my->yaw) * moveAnim;
		my->y = oy + (odist + 4.0) * sin(my->yaw) * moveAnim;
	}

	if ( !damageFrames || multiplayer == CLIENT )
	{
		return;
	}

	Entity* parent = uidToEntity(my->parent);
	if ( !parent )
	{
		list_RemoveNode(my->mynode);
		return;
	}

	parent->sawtrapResetDelay = std::max(parent->sawtrapResetDelay, 25);

	std::vector<list_t*> entLists = TileEntityList.getEntitiesWithinRadiusAroundEntity(my, 1);
	for ( auto it = entLists.begin(); it != entLists.end(); ++it )
	{
		list_t* currentList = *it;
		for ( node_t* node = currentList->first; node != nullptr; node = node->next )
		{
			if ( Entity* entity = (Entity*)node->element )
			{
				if ( entity->behavior == &actPlayer || entity->behavior == &actMonster )
				{
					if ( entity->monsterIsTargetable(true) && entityInsideEntity(my, entity) )
					{
						if ( auto props = getParticleEmitterHitProps(my->getUID(), entity) )
						{
							if ( props->tick > ticks )
							{
								continue;
							}
							if ( props->hits > 0 && (ticks - props->tick) < 10 )
							{
								continue;
							}
							if ( props->hits > 5 )
							{
								continue;
							}

							if ( Stat* stats = entity->getStats() )
							{
								int damage = getSpellDamageFromID(SPELL_SAW_TRAP_BLADE, my, nullptr, my, getSawTrapBonusSpellPower(my, SPELL_SAW_TRAP_BLADE) / 100.0);

								if ( entity->onEntityTrapHitSacredPath(my) )
								{
									if ( entity->behavior == &actPlayer )
									{
										messagePlayerColor(entity->skill[2], MESSAGE_COMBAT, makeColorRGB(0, 255, 0),
											Language::get(7454));
									}
									playSoundEntity(entity, 166, 128);
									props->hits = 6;
									props->tick = ticks + 50;
								}
								else if ( applyGenericMagicDamage(my, entity, *my, SPELL_SAW_TRAP_BLADE, damage, false) )
								{
									stats->killer = KilledBy::SAW_BLADE;
									entity->setObituary(Language::get(7448));

									if ( props->hits == 0 )
									{
										messagePlayerColor(entity->isEntityPlayer(), MESSAGE_STATUS, makeColorRGB(255, 0, 0), Language::get(7446));
									}

									if ( !stats->getEffectActive(EFF_BLEEDING) )
									{
										int duration = getSpellEffectDurationFromID(SPELL_SAW_TRAP_BLADE, my, nullptr, my);
										if ( entity->setEffect(EFF_BLEEDING, true, duration, false) )
										{
											int duration2 = getSpellEffectDurationSecondaryFromID(SPELL_SAW_TRAP_BLADE, my, nullptr, my);
											if ( (local_rng.rand() % 5 == 0) && entity->setEffect(EFF_RUPTURE, true, duration2, false) )
											{
												if ( Entity* gib = spawnGib(entity) )
												{
													if ( gib->sprite >= 0 )
													{
														if ( Entity* fx = createParticleAestheticOrbit(entity, gib->sprite, 2 * TICKS_PER_SECOND, PARTICLE_EFFECT_RUPTURE) )
														{
															fx->flags[INVISIBLE] = true;
														}
														serverSpawnMiscParticles(entity, PARTICLE_EFFECT_RUPTURE, gib->sprite, 0, 2 * TICKS_PER_SECOND);
													}
												}
												messagePlayerColor(entity->isEntityPlayer(), MESSAGE_STATUS, makeColorRGB(255, 0, 0), Language::get(2451));
											}
											else
											{
												messagePlayerColor(entity->isEntityPlayer(), MESSAGE_STATUS, makeColorRGB(255, 0, 0), Language::get(701));
											}
											if ( parent )
											{
												stats->bleedInflictedBy = 0;
											}
										}
									}
									for ( int i = 0; i < 1; ++i )
									{
										Entity* gib = spawnGib(entity);
										serverSpawnGibForClient(gib);
									}

									if ( entity->setEffect(EFF_KNOCKBACK, true, 30, false) )
									{
										real_t pushbackMultiplier = 0.5;
										real_t tangent = my->yaw;// atan2(entity->y - my->y, entity->x - my->x);
										if ( entity->behavior == &actPlayer )
										{
											if ( !players[entity->skill[2]]->isLocalPlayer() )
											{
												entity->monsterKnockbackVelocity = pushbackMultiplier;
												entity->monsterKnockbackTangentDir = tangent;
												serverUpdateEntityFSkill(entity, 11);
												serverUpdateEntityFSkill(entity, 9);
											}
											else
											{
												entity->monsterKnockbackVelocity = pushbackMultiplier;
												entity->monsterKnockbackTangentDir = tangent;
											}
										}
										else if ( entity->behavior == &actMonster )
										{
											entity->vel_x = cos(tangent) * pushbackMultiplier;
											entity->vel_y = sin(tangent) * pushbackMultiplier;
											entity->monsterKnockbackVelocity = 0.01;
											entity->monsterKnockbackUID = parent ? parent->getUID() : 0;
											entity->monsterKnockbackTangentDir = tangent;
										}
									}
									props->hits++;
									props->tick = ticks;
								}
							}
						}
					}
				}
			}
		}
	}
}

void actSawTrapMid(Entity* my)
{
	if ( !my ) { return; }

#ifdef DEBUG_SAW_TRAP_MAP
	my->setEntityShowOnMap(Entity::EntityShowMapSource::SHOW_MAP_DETECT_MONSTER_NOBLINK, 30 * TICKS_PER_SECOND);
#endif

	if ( my->actTrapSabotaged == 0 )
	{
#ifdef USE_FMOD
		if ( my->sawtrapAmbience == 0 )
		{
			my->sawtrapAmbience--;
			my->stopEntitySound();
			my->entity_sound = playSoundEntityLocal(my, 149, 64);
		}
		if ( my->entity_sound )
		{
			bool playing = false;
			my->entity_sound->isPlaying(&playing);
			if ( !playing )
			{
				my->entity_sound = nullptr;
			}
		}
#else
		my->sawtrapAmbience--;
		if ( my->sawtrapAmbience <= 0 )
		{
			my->sawtrapAmbience = TICKS_PER_SECOND * 30;
			playSoundEntityLocal(my, 149, 64);
		}
#endif
	}
	else
	{
		if ( my->actTrapSabotaged != 0 )
		{
			sawTrapOnDestroy(my);
		}

#ifdef USE_FMOD
		my->stopEntitySound();
#endif
		return;
	}

	sawTrapAmbientEffects(my);

	if ( multiplayer == CLIENT )
	{
		return;
	}

	// just some code to not optimise into sawTrapEnd
	if ( !my->flags[PASSABLE] )
	{
		my->flags[PASSABLE] = true;
	}

	if ( my->sawtrapActiveTime > 0 )
	{
		--my->sawtrapActiveTime;
		if ( my->sawtrapActiveTime == 0 )
		{
			CastSpellProps_t props;
			props.target_x = my->x;
			props.target_y = my->y;
			props.wallDir = my->sawtrapDir;
			props.powerBonusPercent = getSawTrapBonusSpellPower(my, SPELL_FIRE_WALL);
			castSpell(my->getUID(), getSpellFromID(SPELL_FIRE_WALL), false, true, false, &props);
		}
	}
}

void actSawTrapEnd(Entity* my)
{
	if ( !my ) { return; }

#ifdef DEBUG_SAW_TRAP_MAP
	my->setEntityShowOnMap(Entity::EntityShowMapSource::SHOW_MAP_DETECT_MONSTER_NOBLINK, 30 * TICKS_PER_SECOND);
#endif

	if ( my->actTrapSabotaged == 0 )
	{
#ifdef USE_FMOD
		if ( my->sawtrapAmbience == 0 )
		{
			my->sawtrapAmbience--;
			my->stopEntitySound();
			my->entity_sound = playSoundEntityLocal(my, 149, 64);
		}
		if ( my->entity_sound )
		{
			bool playing = false;
			my->entity_sound->isPlaying(&playing);
			if ( !playing )
			{
				my->entity_sound = nullptr;
			}
		}
#else
		my->sawtrapAmbience--;
		if ( my->sawtrapAmbience <= 0 )
		{
			my->sawtrapAmbience = TICKS_PER_SECOND * 30;
			playSoundEntityLocal(my, 149, 64);
		}
#endif
	}
	else
	{
		if ( my->actTrapSabotaged != 0 )
		{
			sawTrapOnDestroy(my);
		}

#ifdef USE_FMOD
		my->stopEntitySound();
#endif
		return;
	}

	sawTrapAmbientEffects(my);

	if ( multiplayer == CLIENT )
	{
		return;
	}

	if ( my->sawtrapActiveTime > 0 )
	{
		--my->sawtrapActiveTime;
		if ( my->sawtrapActiveTime == 0 )
		{
			CastSpellProps_t props;
			props.target_x = my->x;
			props.target_y = my->y;
			props.wallDir = my->sawtrapDir;
			props.powerBonusPercent = getSawTrapBonusSpellPower(my, SPELL_FIRE_WALL);
			castSpell(my->getUID(), getSpellFromID(SPELL_FIRE_WALL), false, true, false, &props);
		}
	}
}

#define CLAW_TIMER my->skill[5]
#define CLAW_TARGET my->skill[6]
#define CLAW_LAST_STATE my->skill[7]
#define CLAW_RETRIEVE_CONTAINER my->skill[11]
#define CLAW_INTERVAL 150
#define CLAW_TARGET_FLAG_METAL (1 << 0)
#define CLAW_TARGET_FLAG_MAGIC (1 << 1)
#define CLAW_TARGET_FLAG_ORB_BLUE (1 << 2)
#define CLAW_TARGET_FLAG_ORB_GREEN (1 << 3)
#define CLAW_TARGET_FLAG_ORB_RED (1 << 4)
#define CLAW_TARGET_FLAG_ORB_PURPLE (1 << 5)
#define CLAW_TARGET_FLAG_ORB_WHITE (1 << 6)
#define CLAW_TARGET_FLAG_ORB_BLACK (1 << 7)
#define CLAW_TARGET_FLAG_SHERMAN (1 << 8)
#define CLAW_TARGET_FLAG_SHOPKEEP (1 << 9)
void actAutomatClawItem(Entity* my)
{
	if ( !my ) { return; }

	my->flags[INVISIBLE] = true;

	Entity* parent = uidToEntity(my->parent);
	if ( !parent )
	{
		return;
	}

	my->removeLightField();
	
	{
		if ( parent->automatClawState == 1 || (parent->automatClawState == 2 && parent->skill[5] < CLAW_INTERVAL / 2) )
		{
			if ( my->sprite != parent->automatClawItemModel )
			{
				my->bNeedsRenderPositionInit = true;
			}
			my->sprite = parent->automatClawItemModel;
			my->x = parent->x;
			my->y = parent->y;
			my->z = parent->z + 9.0;

			if ( parent->automatClawItemModel != 0 )
			{
				my->flags[INVISIBLE] = false;
			}

			if ( !my->flags[INVISIBLE] || parent->automatClawAestheticLight != 0 )
			{
				if ( parent->automatClawItemModel == 602 )
				{
					my->light = addLight(my->x / 16, my->y / 16, "orb_blue");
				}
				else if ( parent->automatClawItemModel == 603 )
				{
					my->light = addLight(my->x / 16, my->y / 16, "orb_red");
				}
				else if ( parent->automatClawItemModel == 604 )
				{
					my->light = addLight(my->x / 16, my->y / 16, "orb_purple");
				}
				else if ( parent->automatClawItemModel == 605 )
				{
					my->light = addLight(my->x / 16, my->y / 16, "orb_green");
				}
				else if ( parent->automatClawItemModel == 2714 )
				{
					my->light = addLight(my->x / 16, my->y / 16, "orb_white");
				}
				else if ( parent->automatClawItemModel == 2715 )
				{
					my->light = addLight(my->x / 16, my->y / 16, "orb_black");
				}
				else
				{
					my->light = addLight(my->x / 16, my->y / 16, "automat_claw");
				}
			}
		}
	}
}

std::map<Uint32, std::pair<std::vector<Uint32>, Uint32>> Player::PlayerMechanics_t::clawTargets;
int automatClawGrab(Entity* my, Entity* retrieve, Entity* target, bool checkResultOnly)
{
	if ( !retrieve || !my )
	{
		return 0;
	}

	int metal = 0;
	int magic = 0;
	int result = 0;
	if ( target && target->behavior == &actColliderDecoration )
	{
		if ( target->colliderDamageTypes == editorEntityData.getColliderIndexFromName("crystalgolem2_inactive") )
		{
			if ( (target->colliderAutomatStatus & CLAW_TARGET_FLAG_METAL) == 0 )
			{
				metal = 50;
			}
			else if ( (target->colliderAutomatStatus & CLAW_TARGET_FLAG_MAGIC) == 0 )
			{
				magic = 50;
			}
		}
		else if ( target->colliderDamageTypes == editorEntityData.getColliderIndexFromName("automaton_inactive") )
		{
			metal = 30;
		}
		else if ( target->colliderDamageTypes == editorEntityData.getColliderIndexFromName("automaton_store_inactive") )
		{
			metal = 30;
		}
		else if ( target->colliderDamageTypes == editorEntityData.getColliderIndexFromName("crystalgolem_inactive") )
		{
			magic = 50;
		}
	}

	if ( retrieve->behavior == &actPedestalBase )
	{
		bool orb = true;
		if ( orb )
		{
			if ( retrieve->pedestalHasOrb != 0 )
			{
				int sprite = pedestalHasOrbToSprite(retrieve->pedestalHasOrb);
				result = sprite;

				if ( !checkResultOnly )
				{
					my->automatClawItemModel = sprite;
					serverUpdateEntitySkill(my, 4);
					retrieve->pedestalHasOrb = 0;
					serverUpdateEntitySkill(retrieve, 0);

					// power on/off the circuit if it hasn't updated
					if ( retrieve->pedestalPowerStatus == 1 && !retrieve->pedestalInvertedPower )
					{
						retrieve->toggleSwitch(8);
					}
					else if ( retrieve->pedestalPowerStatus == 0 && retrieve->pedestalInvertedPower )
					{
						retrieve->toggleSwitch(8);
					}
				}
				return result;
			}
		}
	}
	else if ( retrieve->behavior == &actChest )
	{
		if ( !target )
		{
			return 0;
		}
		if ( metal > 0 || magic > 0 )
		{
			if ( retrieve->chestStatus == 0 && retrieve->chestVoidState == 0 )
			{
				if ( list_t* inventory = retrieve->getChestInventoryList() )
				{
					int qtyMetal = 0;
					int qtyMagic = 0;

					std::vector<Item*> metals;
					std::vector<Item*> metals_compact;
					std::vector<Item*> magics;
					std::vector<Item*> magics_compact;

					node_t* nextnode = nullptr;
					for ( auto node = inventory->first; node != NULL; node = nextnode )
					{
						nextnode = node->next;
						Item* item = (Item*)node->element;
						if ( item->type == TOOL_METAL_SCRAP )
						{
							qtyMetal += item->count;
							metals.push_back(item);
						}
						else if ( item->type == TOOL_COMPACT_METAL_SCRAP )
						{
							qtyMetal += item->count * GenericGUIMenu::TinkerGUI_t::COMPACT_SCRAP_QTY;
							metals_compact.push_back(item);
						}
						else if ( item->type == TOOL_MAGIC_SCRAP )
						{
							qtyMagic += item->count;
							magics.push_back(item);
						}
						else if ( item->type == TOOL_COMPACT_MAGIC_SCRAP )
						{
							qtyMagic += item->count * GenericGUIMenu::TinkerGUI_t::COMPACT_SCRAP_QTY;
							magics_compact.push_back(item);
						}
					}

					if ( metal > 0 )
					{
						if ( qtyMetal >= metal )
						{
							result = items[TOOL_METAL_SCRAP].index;
							if ( !checkResultOnly )
							{
								my->automatClawItemModel = result;
								serverUpdateEntitySkill(my, 4);

								for ( auto item : metals_compact )
								{
									if ( metal <= 0 ) { break; }
									while ( item->count )
									{
										metal -= GenericGUIMenu::TinkerGUI_t::COMPACT_SCRAP_QTY;
										item->count--;
										if ( metal <= 0 ) { break; }
									}
									if ( item->count <= 0 )
									{
										list_RemoveNode(item->node);
									}
								}
								for ( auto item : metals )
								{
									if ( metal <= 0 ) { break; }
									while ( item->count )
									{
										metal -= 1;
										item->count--;
										if ( metal <= 0 ) { break; }
									}
									if ( item->count <= 0 )
									{
										list_RemoveNode(item->node);
									}
								}
							}

							return result;
						}
					}
					else if ( magic > 0 )
					{
						if ( qtyMagic >= magic )
						{
							result = items[TOOL_MAGIC_SCRAP].index;
							if ( !checkResultOnly )
							{
								my->automatClawItemModel = result;
								serverUpdateEntitySkill(my, 4);

								for ( auto item : magics_compact )
								{
									if ( magic <= 0 ) { break; }
									while ( item->count )
									{
										magic -= GenericGUIMenu::TinkerGUI_t::COMPACT_SCRAP_QTY;
										item->count--;
										if ( magic <= 0 ) { break; }
									}
									if ( item->count <= 0 )
									{
										list_RemoveNode(item->node);
									}
								}
								for ( auto item : magics )
								{
									if ( magic <= 0 ) { break; }
									while ( item->count )
									{
										magic -= 1;
										item->count--;
										if ( magic <= 0 ) { break; }
									}
									if ( item->count <= 0 )
									{
										list_RemoveNode(item->node);
									}
								}
							}

							return result;
						}
					}
				}
			}
		}
	}

	return result;
}

void actAutomatClawCircuit(Entity* my)
{
	if ( !my ) { return; }

	if ( multiplayer == CLIENT ) { return; }

	if ( Entity* parent = uidToEntity(my->parent) )
	{
		if ( parent->automatClawState == 0 )
		{
			if ( my->skill[28] == 2 )
			{
				Sint32 setState = 1;
				parent->skill[11] = 0; // CLAW_RETRIEVE_CONTAINER
				auto& clawTargets = Player::PlayerMechanics_t::clawTargets;
				auto find = clawTargets.find(parent->getUID());
				if ( find != clawTargets.end() )
				{
					if ( Entity* retrieve = uidToEntity(find->second.second) )
					{
						bool anyTarget = false;
						for ( Uint32 uid : find->second.first )
						{
							Entity* target = uidToEntity(uid);
							{
								if ( automatClawGrab(parent, retrieve, target, true) )
								{
									if ( target )
									{
										int x = static_cast<int>(target->x / 16);
										int y = static_cast<int>(target->y / 16);
										setState |= (x & 0xFF) << 16;
										setState |= (y & 0xFF) << 24;
									}

									parent->skill[6] = target ? target->getUID() : 0; // CLAW_TARGET
									parent->skill[11] = retrieve->getUID(); // CLAW_RETRIEVE_CONTAINER
									anyTarget = true;
									break;
								}
							}
						}
						if ( !anyTarget )
						{
							setState = 4; // error grab
						}
					}
					else
					{
						setState = 4; // error grab
					}
				}
				parent->automatClawState = setState;
				serverUpdateEntitySkill(parent, 3);
			}
		}
	}
}


void actAutomatClaw(Entity* my)
{
	if ( !my ) { return; }

	my->fskill[2] = -16.0;
	my->x = my->fskill[0];
	my->y = my->fskill[1];
	my->z = my->fskill[2];

	my->removeLightField();

	real_t riseHeight = 32.0;
	real_t lowerHeight = 4.0;
	if ( my->automatClawState != 0 )
	{
		if ( my->automatClawState & 0xFFFF0000 )
		{
			my->automatClawX = (my->automatClawState & 0x00FF0000) >> 16;
			my->automatClawY = (my->automatClawState & 0xFF000000) >> 24;
			my->automatClawState = my->automatClawState & 0xFF;
			my->bNeedsRenderPositionInit = true;
			if ( Entity* childEntity = uidToEntity(my->parent) )
			{
				childEntity->x = my->x;
				childEntity->y = my->y;
				childEntity->bNeedsRenderPositionInit = true;
			}
			CLAW_TIMER = 0;
		}

		if ( my->automatClawState == 1 )
		{
			if ( CLAW_LAST_STATE != my->automatClawState )
			{
				CLAW_TIMER = 0;
			}
		}

		CLAW_TIMER = std::min(CLAW_INTERVAL, CLAW_TIMER + 1);

		if ( my->automatClawState == 1 || my->automatClawState == 4 )
		{
			if ( CLAW_TIMER < CLAW_INTERVAL / 2 )
			{
				my->z += lowerHeight * sin(0.5 * PI * CLAW_TIMER / (CLAW_INTERVAL / 2.0));
			}
			else if ( my->automatClawState == 4 )
			{
				my->light = addLight(my->x / 16, my->y / 16, "automat_claw_error");
				if ( CLAW_TIMER == CLAW_INTERVAL / 2 )
				{
					playSoundEntityLocal(my, 938, 92);
				}
				my->z += lowerHeight * sin(0.5 * PI - 0.5 * PI * (CLAW_TIMER - (CLAW_INTERVAL / 2.0)) / (CLAW_INTERVAL / 2.0));
			}
			else
			{
				my->z += lowerHeight - (riseHeight + lowerHeight) * sin(0.5 * PI * (CLAW_TIMER - (CLAW_INTERVAL / 2.0)) / (CLAW_INTERVAL / 2.0));
			}

			my->x += ((local_rng.rand() % 5 == 0) ? 1 : -1) * 0.1;
			my->y += ((local_rng.rand() % 5 == 0) ? 1 : -1) * 0.1;
			my->z += ((local_rng.rand() % 5 == 0) ? 1 : -1) * 0.1;
			if ( CLAW_TIMER == CLAW_INTERVAL )
			{
				if ( my->automatClawState == 4 )
				{
					my->automatClawState = 0;
					my->automatClawItemModel = 0;
					my->z = my->fskill[2];
					CLAW_TIMER = 0;
				}
				else
				{
					my->automatClawState = 2;
				}
				my->z = my->fskill[2];
				CLAW_TIMER = 0;
			}
		}

		if ( my->automatClawState == 2 )
		{
			if ( CLAW_TIMER < CLAW_INTERVAL / 2 )
			{
				my->z += -riseHeight + (riseHeight + lowerHeight) * sin(0.5 * PI * CLAW_TIMER / (CLAW_INTERVAL / 2.0));
			}
			else
			{
				my->z += lowerHeight - (riseHeight + lowerHeight) * sin(0.5 * PI * (CLAW_TIMER - (CLAW_INTERVAL / 2.0)) / (CLAW_INTERVAL / 2.0));
			}

			if ( CLAW_TIMER == 0 )
			{
				my->bNeedsRenderPositionInit = true;
				if ( Entity* childEntity = uidToEntity(my->parent) )
				{
					childEntity->x = my->x;
					childEntity->y = my->y;
					childEntity->bNeedsRenderPositionInit = true;
				}
			}
			my->x = my->automatClawX * 16.0 + 8.0;
			my->y = my->automatClawY * 16.0 + 8.0;

			my->x += ((local_rng.rand() % 5 == 0) ? 1 : -1) * 0.1;
			my->y += ((local_rng.rand() % 5 == 0) ? 1 : -1) * 0.1;
			my->z += ((local_rng.rand() % 5 == 0) ? 1 : -1) * 0.1;
			if ( CLAW_TIMER == CLAW_INTERVAL )
			{
				my->automatClawState = 3;
				my->z = my->fskill[2];
				CLAW_TIMER = 0;
			}
		}

		if ( my->automatClawState == 3 )
		{
			if ( CLAW_TIMER == 0 )
			{
				my->bNeedsRenderPositionInit = true;
				if ( Entity* childEntity = uidToEntity(my->parent) )
				{
					childEntity->x = my->x;
					childEntity->y = my->y;
					childEntity->bNeedsRenderPositionInit = true;
				}
			}
			my->z += -(riseHeight) + (riseHeight) * sin(0.5 * PI * (CLAW_TIMER / ((real_t)CLAW_INTERVAL)));

			my->x += ((local_rng.rand() % 5 == 0) ? 1 : -1) * 0.1;
			my->y += ((local_rng.rand() % 5 == 0) ? 1 : -1) * 0.1;
			my->z += ((local_rng.rand() % 5 == 0) ? 1 : -1) * 0.1;
			if ( CLAW_TIMER == CLAW_INTERVAL )
			{
				my->automatClawState = 0;
				my->automatClawItemModel = 0;
				my->z = my->fskill[2];
				CLAW_TIMER = 0;
			}
		}

		real_t volume = 1.0;
		if ( my->automatClawAestheticLight )
		{
			volume = 0.5;
		}
		if ( CLAW_TIMER == 1 )
		{
			if ( my->automatClawState == 1 || my->automatClawState == 4 )
			{
				playSoundEntityLocal(my, 257, 128 * volume);
				playSoundEntityLocal(my, 264, 128 * volume);
				playSoundEntityLocal(my, 259, 32 * volume);
			}
		}
		
		if ( my->automatClawState == 2 || my->automatClawState == 3 )
		{
			if ( CLAW_TIMER == 1 )
			{
				playSoundEntityLocal(my, 257, 128 * volume);
				playSoundEntityLocal(my, 264, 128 * volume);
				playSoundEntityLocal(my, 259, 32 * volume);
			}
		}
	}
	else
	{
		CLAW_TIMER = 0;
	}

	CLAW_LAST_STATE = my->automatClawState;

	if ( multiplayer == CLIENT )
	{
		return;
	}

	if ( my->automatClawAestheticLight == 1 )
	{
		return;
	}

	if ( my->ticks == 1 && !strcmp(map.filename, "automat.lmp") )
	{
		if ( (my->automatClawX == 17 && my->automatClawY == 6)
			|| (my->automatClawX == 16 && my->automatClawY == 8)
			|| (my->automatClawX == 6 && my->automatClawY == 1)
			|| (my->automatClawX >= 4 && my->automatClawX <= 10
				&& my->automatClawY >= 19 && my->automatClawY <= 23)
			|| (my->automatClawX >= 4 && my->automatClawX <= 10
				&& my->automatClawY >= 10 && my->automatClawY <= 14) )
		{
			int colliderType = -1;
			if ( (my->automatClawX == 17 && my->automatClawY == 6) )
			{
				colliderType = editorEntityData.getColliderIndexFromName("automaton_inactive");
			}
			else if ( (my->automatClawX >= 4 && my->automatClawX <= 10 
				&& my->automatClawY >= 19 && my->automatClawY <= 23)
				|| (my->automatClawX >= 4 && my->automatClawX <= 10
					&& my->automatClawY >= 10 && my->automatClawY <= 14) )
			{
				colliderType = editorEntityData.getColliderIndexFromName("automaton_store_inactive");
			}
			else if ( (my->automatClawX == 16 && my->automatClawY == 8) )
			{
				colliderType = editorEntityData.getColliderIndexFromName("crystalgolem_inactive");
			}
			else if ( (my->automatClawX == 6 && my->automatClawY == 1) )
			{
				colliderType = editorEntityData.getColliderIndexFromName("crystalgolem2_inactive");
			}
			if ( colliderType >= 0 )
			{
				auto& clawTargets = Player::PlayerMechanics_t::clawTargets;
				for ( auto node = map.entities->first; node; node = node->next )
				{
					if ( Entity* entity = (Entity*)node->element )
					{
						if ( entity->behavior == &actColliderDecoration
							&& entity->colliderDamageTypes == colliderType )
						{
							int x = static_cast<int>(entity->x / 16);
							int y = static_cast<int>(entity->y / 16);
							if ( x >= 15 && x <= 19 && y >= 1 && y <= 8 )
							{
								clawTargets[my->getUID()].first.push_back(entity->getUID());
							}
							else if ( x == my->automatClawX && y == my->automatClawY
								&& entity->colliderDamageTypes == editorEntityData.getColliderIndexFromName("crystalgolem2_inactive") )
							{
								clawTargets[my->getUID()].first.push_back(entity->getUID());
							}
							else if ( x == my->automatClawX && y == my->automatClawY
								&& entity->colliderDamageTypes == editorEntityData.getColliderIndexFromName("automaton_store_inactive") )
							{
								clawTargets[my->getUID()].first.push_back(entity->getUID());
							}
						}
						else if ( entity->behavior == &actChest
							&& static_cast<int>(entity->x / 16) == my->automatClawStartX
							&& static_cast<int>(entity->y / 16) == my->automatClawStartY )
						{
							clawTargets[my->getUID()].second = entity->getUID();
						}
						else if ( entity->behavior == &actPedestalBase
							&& static_cast<int>(entity->x / 16) == my->automatClawStartX
							&& static_cast<int>(entity->y / 16) == my->automatClawStartY )
						{
							clawTargets[my->getUID()].second = entity->getUID();
						}
					}
				}
			}
		}
	}

	if ( my->automatClawState == 2 && (CLAW_TIMER == (CLAW_INTERVAL / 2)) )
	{
		if ( Entity* target = uidToEntity(CLAW_TARGET) )
		{
			if ( target->behavior == &actColliderDecoration )
			{
				bool doSound = true;

				if ( my->automatClawItemModel == 602 )
				{
					createParticleFociSorcery(target, SPELL_NONE, true);
					target->colliderAutomatStatus |= CLAW_TARGET_FLAG_ORB_BLUE;
				}
				else if ( my->automatClawItemModel == 605 )
				{
					createParticleFociDark(target, SPELL_SLOW, true);
					target->colliderAutomatStatus |= CLAW_TARGET_FLAG_ORB_GREEN;
				}
				else if ( my->automatClawItemModel == 603 )
				{
					createParticleFociDark(target, SPELL_CONFLICT, true);
					target->colliderAutomatStatus |= CLAW_TARGET_FLAG_ORB_RED;
				}
				else if ( my->automatClawItemModel == 604 )
				{
					createParticleFociSorcery(target, SPELL_FORCE_BOMBARDMENT, true);
					target->colliderAutomatStatus |= CLAW_TARGET_FLAG_ORB_PURPLE;
				}
				else if ( my->automatClawItemModel == 2714 )
				{
					createParticleFociLight(target, SPELL_NONE, true);
					target->colliderAutomatStatus |= CLAW_TARGET_FLAG_ORB_WHITE;
				}
				else if ( my->automatClawItemModel == 2715 )
				{
					createParticleFociDark(target, SPELL_NONE, true);
					target->colliderAutomatStatus |= CLAW_TARGET_FLAG_ORB_BLACK;
				}
				else if ( my->automatClawItemModel == items[TOOL_METAL_SCRAP].index )
				{
					createParticleFociSorcery(target, SPELL_PARALYZE_RAY, true);

					if ( target->colliderDamageTypes == editorEntityData.getColliderIndexFromName("crystalgolem_inactive")
						|| target->colliderDamageTypes == editorEntityData.getColliderIndexFromName("crystalgolem2_inactive") )
					{
						target->colliderAutomatStatus |= CLAW_TARGET_FLAG_METAL;
					}
					else if ( target->colliderDamageTypes == editorEntityData.getColliderIndexFromName("automaton_inactive") )
					{
						target->colliderAutomatStatus |= CLAW_TARGET_FLAG_METAL;
						target->colliderCurrentHP = -999;
					}
					else if ( target->colliderDamageTypes == editorEntityData.getColliderIndexFromName("automaton_store_inactive") )
					{
						target->colliderAutomatStatus |= CLAW_TARGET_FLAG_METAL;
						target->colliderAutomatStatus |= CLAW_TARGET_FLAG_SHOPKEEP;
						int roll = my->entity_rng ? my->entity_rng->rand() % 4 : local_rng.rand() % 4;
						int shopType = 0;
						switch ( roll )
						{
						case 0:
							shopType = 0; // arms and armor
							break;
						case 1:
							shopType = 2; // jewelry
							break;
						case 2:
							shopType = 3; // bookstore
							break;
						case 3:
							shopType = 4; // potions
							break;
						default:
							break;
						}
						target->colliderAutomatStatus |= ((shopType & 0xFFFF) << 16);
						target->colliderCurrentHP = -999;
					}
				}
				else if ( my->automatClawItemModel == items[TOOL_MAGIC_SCRAP].index )
				{
					createParticleFociSorcery(target, SPELL_NONE, true);

					if ( target->colliderDamageTypes == editorEntityData.getColliderIndexFromName("crystalgolem2_inactive") )
					{
						target->colliderAutomatStatus |= CLAW_TARGET_FLAG_MAGIC;
						bool success = false;
						for ( auto node = map.creatures->first; node; node = node->next )
						{
							if ( Entity* entity = (Entity*)node->element )
							{
								if ( entity->behavior == &actMonster )
								{
									if ( Stat* entitystats = entity->getStats() )
									{
										if ( entitystats->type == KOBOLD && entitystats->getAttribute("special_npc") == "sherman" )
										{
											spawnPoof(entity->x, entity->y, entity->z, 1.0, true);
											playSoundEntity(entity, 77, 64);
											entity->removeMonsterDeathNodes();
											list_RemoveNode(entity->mynode);
											target->colliderCurrentHP = -999;
											target->colliderHideMonster = CRYSTALGOLEM;
											target->colliderAutomatStatus |= CLAW_TARGET_FLAG_SHERMAN;
											success = true;
											break;
										}
									}
								}
							}
						}
					}
					else if ( target->colliderDamageTypes == editorEntityData.getColliderIndexFromName("crystalgolem_inactive") )
					{
						target->colliderAutomatStatus |= CLAW_TARGET_FLAG_MAGIC;
						target->colliderCurrentHP = 0;
					}
				}
				else
				{
					doSound = false;
				}

				if ( doSound )
				{
					playSoundEntity(target, 887, 128);
					playSoundEntity(target, 274, 128);
				}
			}
		}
		else
		{
			ItemType type = WOODEN_SHIELD;
			switch ( my->automatClawItemModel )
			{
			case 602:
				type = ARTIFACT_ORB_BLUE;
				break;
			case 603:
				type = ARTIFACT_ORB_RED;
				break;
			case 604:
				type = ARTIFACT_ORB_PURPLE;
				break;
			case 605:
				type = ARTIFACT_ORB_GREEN;
				break;
			case 2714:
				type = ARTIFACT_ORB_WHITE;
				break;
			case 2715:
				type = ARTIFACT_ORB_BLACK;
				break;
			default:
				break;
			}
			if ( type != WOODEN_SHIELD )
			{
				Item* item = newItem(type, EXCELLENT, 0, 1, 0, true, nullptr);
				if ( Entity* dropped = dropItemMonster(item, my, nullptr) )
				{
					if ( Entity* clawItem = uidToEntity(my->parent) )
					{
						dropped->z = clawItem->z;
					}
					dropped->vel_x = 0.0;
					dropped->vel_y = 0.0;
					dropped->vel_z = -.5;
				}
				else
				{
					free(item);
					item = nullptr;
				}
				my->automatClawItemModel = 0;
				playSoundEntity(my, 938, 92);
			}
		}
	}

	if ( my->automatClawState == 1 && (CLAW_TIMER == (CLAW_INTERVAL / 2)) )
	{
		if ( automatClawGrab(my, uidToEntity(CLAW_RETRIEVE_CONTAINER), uidToEntity(CLAW_TARGET), false) )
		{

		}
		else
		{
			playSoundEntity(my, 938, 92); // error sound
		}

		//int tx = my->automatClawX;
		//int ty = my->automatClawY;
		//bool found = false;
		//std::vector<list_t*> entLists = TileEntityList.getEntitiesWithinRadius(tx, ty, 1);
		//for ( auto it = entLists.begin(); it != entLists.end(); ++it )
		//{
		//	list_t* currentList = *it;
		//	for ( node_t* node = currentList->first; node != nullptr; node = node->next )
		//	{
		//		if ( Entity* entity = (Entity*)node->element )
		//		{
		//			if ( entity->behavior == &actColliderDecoration )
		//			{
		//				if ( static_cast<int>(entity->x / 16) == tx
		//					&& static_cast<int>(entity->y / 16) == ty )
		//				{
		//					if ( entity->behavior == &actColliderDecoration
		//						&& (entity->colliderDamageTypes == editorEntityData.getColliderIndexFromName("crystalgolem2_inactive")
		//							|| entity->colliderDamageTypes == editorEntityData.getColliderIndexFromName("automaton_inactive")
		//							|| entity->colliderDamageTypes == editorEntityData.getColliderIndexFromName("crystalgolem_inactive")) )
		//					{
		//						found = true;
		//						CLAW_TARGET = entity->getUID();
		//					}
		//				}
		//			}
		//		}
		//	}
		//}

		//if ( !found )
		//{

		//}

		//if ( found )
		//{
		//	int tx = my->automatClawStartX != 0 ? my->automatClawStartX : my->x;
		//	int ty = my->automatClawStartY != 0 ? my->automatClawStartY : my->y;
		//	std::vector<list_t*> entLists = TileEntityList.getEntitiesWithinRadius(tx, ty, 1);
		//	for ( auto it = entLists.begin(); it != entLists.end(); ++it )
		//	{
		//		list_t* currentList = *it;
		//		for ( node_t* node = currentList->first; node != nullptr; node = node->next )
		//		{
		//			if ( Entity* entity = (Entity*)node->element )
		//			{
		//				if ( entity->behavior == &actPedestalBase )
		//				{
		//					if ( static_cast<int>(entity->x / 16) == static_cast<int>(my->x / 16)
		//						&& static_cast<int>(entity->y / 16) == static_cast<int>(my->y / 16) )
		//					{
		//						if ( entity->pedestalHasOrb != 0 )
		//						{
		//							int sprite = pedestalHasOrbToSprite(entity->pedestalHasOrb);
		//							my->automatClawItemModel = sprite;
		//							serverUpdateEntitySkill(my, 4);
		//							entity->pedestalHasOrb = 0;
		//							serverUpdateEntitySkill(entity, 0);

		//							// power on/off the circuit if it hasn't updated
		//							if ( entity->pedestalPowerStatus == 1 && !entity->pedestalInvertedPower )
		//							{
		//								entity->toggleSwitch(8);
		//							}
		//							else if ( entity->pedestalPowerStatus == 0 && entity->pedestalInvertedPower )
		//							{
		//								entity->toggleSwitch(8);
		//							}
		//						}
		//					}
		//				}
		//			}
		//		}
		//	}
		//}
	}
}

#define FLOOR_EVENT_SPAWNER_ACTIVE my->skill[0]
#define FLOOR_EVENT_SPAWNER_TYPE my->skill[1]
#define FLOOR_EVENT_SPAWNER_INFO my->skill[3]
#define FLOOR_EVENT_SPAWNER_INDEX my->skill[4]
void actFloorEventSpawner(Entity* my)
{
	if ( multiplayer == CLIENT )
	{
		return;
	}

	BaronyRNG& rng = my->entity_rng ? *my->entity_rng : local_rng;

	if ( my->ticks == 1 && FLOOR_EVENT_SPAWNER_INDEX == 0 )
	{
		if ( currentlevel >= 6 )
		{
			int level = currentlevel;
			BaronyRNG wanted_rng;
			wanted_rng.seedBytes(&uniqueGameKey, sizeof(uniqueGameKey));

			int prevFloor = 1;
			while ( level >= LENGTH_OF_LEVEL_REGION )
			{
				prevFloor = wanted_rng.rand() % 2 ? 1 : 4;
				level -= LENGTH_OF_LEVEL_REGION;
			}

			int whichFloor = wanted_rng.rand() % 2 ? 1 : 4;
			if ( currentlevel % LENGTH_OF_LEVEL_REGION == whichFloor )
			{
				for ( int i = 0; i < MAXPLAYERS; ++i )
				{
					if ( client_disconnected[i] )
					{
						continue;
					}
					if ( ShopkeeperPlayerHostility.getWantedLevel(i) >= ShopkeeperPlayerHostility_t::WANTED_FOR_KILL )
					{
						players[i]->mechanics.addFloorEvent(Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_BOUNTY, currentlevel, 0);
						break;
					}
				}
			}
		}

		// floor events
		std::vector<std::pair<int, std::pair<int, int>>> possibleEvents;
		std::vector<unsigned int> chances;
		std::set<int> doneEvents;
		std::set<int> allEvents;
		for ( int i = 0; i < MAXPLAYERS; ++i )
		{
			if ( client_disconnected[i] )
			{
				continue;
			}

			for ( auto it = players[i]->mechanics.floorEvents.begin(); it != players[i]->mechanics.floorEvents.end(); ++it )
			{
				int floor = (it->second >> 8) & 0xFF;
				if ( currentlevel >= floor )
				{
					possibleEvents.push_back(std::make_pair(i, *it));
					allEvents.insert(it->first);
					chances.push_back(1);
				}
			}
		}

		int index = -1;
		bool anychances = false;
		for ( auto& pair : possibleEvents )
		{
			++index;
			if ( pair.second.first == (int)Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_SHOP )
			{
				if ( allEvents.find((int)Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_BOUNTY) != allEvents.end() )
				{
					chances[index] = 0;
				}
			}
			if ( chances[index] > 0 )
			{
				anychances = true;
			}
		}

		while ( anychances )
		{
			int pick = rng.discrete(chances.data(), chances.size());
			auto& ev = possibleEvents[pick];

			int player = ev.first;
			int floor = (ev.second.second >> 8) & 0xFF;
			auto event = ev.second.first;

			if ( event == (int)Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_SHOP
				|| event == (int)Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_BOUNTY )
			{
				int appearance = ev.second.second & 0xFF;

				std::vector<Entity*> spawners;
				std::vector<unsigned int> chances;
				for ( auto node = map.entities->first; node; node = node->next )
				{
					if ( Entity* entity = (Entity*)node->element )
					{
						if ( entity->behavior == &actFloorEventSpawner && entity->skill[0] == 0 )
						{
							spawners.push_back(entity);
							chances.push_back((int)(std::max(1, (int)(entityDist(entity, players[player]->entity) / 16)) * 16));
						}
					}
				}
				if ( spawners.size() )
				{
					auto& rng = spawners.front()->entity_rng ? *spawners.front()->entity_rng : local_rng;
					int pick = rng.discrete(chances.data(), chances.size());

					if ( Entity* spawner = spawners[pick] )
					{
						spawner->skill[0] = 1;
						spawner->skill[1] = event;
						if ( event == (int)Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_SHOP )
						{
							spawner->skill[3] = appearance;
						}
						else if ( event == (int)Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_BOUNTY )
						{
							spawner->skill[3] = player;
						}
						doneEvents.insert((int)event);
						for ( auto it = players[player]->mechanics.floorEvents.begin(); it != players[player]->mechanics.floorEvents.end(); ++it )
						{
							if ( it->first == ev.second.first && it->second == ev.second.second )
							{
								players[player]->mechanics.floorEvents.erase(it);
								break;
							}
						}
					}
				}
			}

			anychances = false;
			int index = -1;
			for ( auto& pair : possibleEvents )
			{
				++index;
				if ( chances[index] > 0 )
				{
					if ( doneEvents.find(event) != doneEvents.end() )
					{
						chances[index] = 0;
					}
				}
				if ( chances[index] > 0 )
				{
					anychances = true;
				}
			}
		}
	}

	if ( FLOOR_EVENT_SPAWNER_ACTIVE != 1 )
	{
		return;
	}

	if ( FLOOR_EVENT_SPAWNER_TYPE == (int)Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_BOUNTY )
	{
		if ( my->ticks != 60 * TICKS_PER_SECOND ) { return; }

		int qty = 2 + (currentlevel >= 15 ? 1 : 0);
		Entity* parent = nullptr;
		for ( int c = 0; c < qty; c++ )
		{
			Entity* entity = summonMonster(HUMAN, my->x, my->y);
			if ( entity )
			{
				createParticleFociDark(entity, SPELL_NONE, true, true);
				playSoundEntity(entity, 902, 128);
				if ( !parent )
				{
					parent = entity;
					entity->parent = 0;
				}
				else
				{
					entity->parent = parent->getUID();
				}
				if ( Stat* followerStats = entity->getStats() )
				{
					followerStats->leader_uid = entity->parent;
					followerStats->setAttribute("special_npc", "bounty hunter");
					followerStats->setAttributeInt("bounty_player", FLOOR_EVENT_SPAWNER_INFO + 1);
					if ( c == 0 )
					{
						followerStats->setAttribute("bounty_type", "melee");
					}
					else if ( c == 1 )
					{
						followerStats->setAttribute("bounty_type", "ranged");
					}
					followerStats->setAttribute("spawn_no_sleep", "1");
					followerStats->monsterForceAllegiance = Stat::MONSTER_FORCE_PLAYER_ENEMY;
					serverUpdateEntityStatFlag(entity, 20);
				}
				entity->seedEntityRNG(rng.getU32());
			}
		}
	}
	else if ( FLOOR_EVENT_SPAWNER_TYPE == (int)Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_SHOP )
	{
		if ( my->ticks != 2 * TICKS_PER_SECOND ) { return; }

		if ( Entity* monster = summonMonster(GNOME, my->x, my->y, false) )
		{
			monster->seedEntityRNG(rng.getU32());
			createParticleFociDark(monster, SPELL_NONE, true, true);
			playSoundEntity(monster, 902, 128);
			if ( Stat* stats = monster->getStats() )
			{
				int shopType = (FLOOR_EVENT_SPAWNER_INFO % NUM_SCROLL_COUPON_OPTIONS) / 3;
				int discount = 1 + (FLOOR_EVENT_SPAWNER_INFO % NUM_SCROLL_COUPON_OPTIONS) % 3;
				stats->setAttributeInt("store_type", shopType);
				stats->setAttributeInt("store_discount", discount * 10);
				stats->setAttribute("special_npc", "wandering shopkeep");
				stats->setAttribute("spawn_no_sleep", "1");
				stats->EDITOR_ITEMS[ITEM_SLOT_WEAPON] = 0;
				stats->EDITOR_ITEMS[ITEM_SLOT_SHIELD] = 0;
				stats->EDITOR_ITEMS[ITEM_SLOT_ARMOR] = 0;
				stats->EDITOR_ITEMS[ITEM_SLOT_HELM] = 0;
				stats->EDITOR_ITEMS[ITEM_SLOT_GLOVES] = 0;
				stats->EDITOR_ITEMS[ITEM_SLOT_BOOTS] = 0;
				stats->EDITOR_ITEMS[ITEM_SLOT_RING] = 0;
				stats->EDITOR_ITEMS[ITEM_SLOT_CLOAK] = 0;
				stats->EDITOR_ITEMS[ITEM_SLOT_AMULET] = 0;
				stats->EDITOR_ITEMS[ITEM_SLOT_MASK] = 0;

				strcpy(stats->name, MonsterData_t::getSpecialNPCName(*stats).c_str());
				monster->sprite = MonsterData_t::getSpecialNPCBaseModel(*stats);

				stats->sex = MALE;
				stats->stat_appearance = local_rng.rand();
				stats->inventory.first = NULL;
				stats->inventory.last = NULL;
				stats->HP = 300;
				stats->MAXHP = 300;
				stats->MP = 200;
				stats->MAXMP = 200;
				stats->OLDHP = stats->HP;
				stats->STR = 20;
				stats->DEX = 7;
				stats->CON = 20;
				stats->INT = 7;
				stats->PER = 25;
				stats->CHR = -10;
				stats->RANDOM_CHR = 3;
				stats->EXP = 0;
				stats->LVL = 20;
				stats->GOLD = 300;
				stats->RANDOM_GOLD = 200;
				stats->HUNGER = 900;
				stats->setProficiencyUnsafe(PRO_SORCERY, 50);
				stats->setProficiencyUnsafe(PRO_MYSTICISM, 50);
				stats->setProficiencyUnsafe(PRO_TRADING, 75);
				stats->setProficiencyUnsafe(PRO_APPRAISAL, 75);

				if ( stats->helmet == nullptr )
				{
					stats->helmet = newItem(HAT_HOOD_ASSASSIN, EXCELLENT, 0, 1, 0, false, nullptr);
					stats->helmet->isDroppable = false;
				}
				if ( stats->cloak == nullptr )
				{
					stats->cloak = newItem(CLOAK_BLACK, EXCELLENT, 0, 1, 0, false, nullptr);
					stats->cloak->isDroppable = false;
				}
				if ( stats->breastplate == nullptr )
				{
					stats->breastplate = newItem(BANDIT_BREASTPIECE, EXCELLENT, 0, 1, 2, false, nullptr);
					stats->breastplate->isDroppable = false;
				}
				if ( stats->weapon == nullptr )
				{
					stats->weapon = newItem(SPELLBOOK_LIGHTNING, EXCELLENT, 0, 1, 0, false, nullptr);
					stats->weapon->isDroppable = false;
				}

				int qty = 2 + (currentlevel >= 15 ? 1 : 0);
				for ( int c = 0; c < qty; c++ )
				{
					Entity* entity = summonMonster(HUMAN, monster->x, monster->y);
					if ( entity )
					{
						entity->parent = monster->getUID();
						if ( Stat* followerStats = entity->getStats() )
						{
							followerStats->leader_uid = entity->parent;
							followerStats->setAttribute("special_npc", "bounty hunter");
							if ( c == 0 )
							{
								followerStats->setAttribute("bounty_type", "melee");
							}
							else if ( c == 1 )
							{
								followerStats->setAttribute("bounty_type", "ranged");
							}
							followerStats->setAttribute("spawn_no_sleep", "1");
						}
						entity->seedEntityRNG(rng.getU32());
					}
				}
			}
		}
	}

	FLOOR_EVENT_SPAWNER_ACTIVE = 2;
}