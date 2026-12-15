/*-------------------------------------------------------------------------------

	BARONY
	File: interface.cpp
	Desc: contains code for game interface

	Copyright 2013-2016 (c) Turning Wheel LLC, all rights reserved.
	See LICENSE for details.

-------------------------------------------------------------------------------*/

#include "../main.hpp"
#include "../files.hpp"
#include "../game.hpp"
#include "interface.hpp"
#include "../ui/GameUI.hpp"
#include "../ui/MainMenu.hpp"
#include "../json.hpp"
#include "../mod_tools.hpp"
#include "../ui/Field.hpp"
#include "../ui/Image.hpp"
#include "../ui/Button.hpp"
#include "../ui/Slider.hpp"
#include "../collision.hpp"
#include "../colors.hpp"
#include "../scrolls.hpp"

static void genericgui_deselect_fn(Widget& widget) {
	if ( widget.isSelected() )
	{
		if ( !inputs.getVirtualMouse(widget.getOwner())->draw_cursor )
		{
			widget.deselect();
		}
	}
}

void getInventoryItemMailAnimSlotPos(Frame* slotFrame, Player* player, int itemx, int itemy, int& outPosX, int& outPosY, int yOffset)
{
	outPosX = slotFrame->getSize().x + slotFrame->getParent()->getSize().x;
	outPosY = slotFrame->getSize().y + (player->inventoryUI.bCompactView ? 8 : 0) + yOffset;
	if ( itemy >= player->inventoryUI.DEFAULT_INVENTORY_SIZEY )
	{
		// backpack slots, add another offset.
		if ( auto invSlotsFrame = player->inventoryUI.frame->findFrame("inventory slots") )
		{
			outPosY += invSlotsFrame->getSize().h;
		}
	}
}

struct MailReward
{
	int weight = 10;
	ItemType type = WOODEN_SHIELD;
	Status status = EXCELLENT;
	int beatitude = 0;
	int countMin = 1;
	int countMax = 1;
};

static std::vector<std::pair<Uint32, MailReward>> mailRewards =
{
// group weight						status bless qty qtymax
	{0, {10, GEM_ROCK,				EXCELLENT, 0, 50, 150} },
	{0, {10, GEM_ROCK,				EXCELLENT, 0, 50, 150} },
	{0, {2, SCROLL_COUPON,			EXCELLENT, 0, 1, 1} },

	{1, {10, FOOD_RATION,			EXCELLENT, 0, 4, 6} },
	{1, {10, POTION_JUICE,			EXCELLENT, 0, 2, 4} },
	{1, {5,  FOOD_RATION_BITTER,	EXCELLENT, 0, 2, 4} },
	{1, {5,  FOOD_RATION_HEARTY,	EXCELLENT, 0, 2, 4} },
	{1, {5,  FOOD_RATION_HERBAL,	EXCELLENT, 0, 2, 4} },
	{1, {5,  FOOD_RATION_SOUR,		EXCELLENT, 0, 2, 4} },
	{1, {5,  FOOD_RATION_SPICY,		EXCELLENT, 0, 2, 4} },
	{1, {5,  FOOD_RATION_SWEET,		EXCELLENT, 0, 2, 4} },
	{1, {5,	 POTION_HEALING,		EXCELLENT, 0, 1, 2} },
	{1, {5,	 POTION_RESTOREMAGIC,	EXCELLENT, 0, 1, 2} },

	{2, {10, SCROLL_REPAIR,			EXCELLENT, 0, 1, 2} },
	{2, {10, SCROLL_REMOVECURSE,	EXCELLENT, 0, 1, 2} },
	{2, {2, SCROLL_ENCHANTWEAPON,	EXCELLENT, 0, 1, 1} },
	{2, {2, SCROLL_ENCHANTARMOR,	EXCELLENT, 0, 1, 1} },
	{2, {10, SCROLL_IDENTIFY,		EXCELLENT, 0, 1, 2} },
	{2, {10, SCROLL_CHARGING,		EXCELLENT, 0, 1, 2} },
	{2, {10, SCROLL_SUMMON,			EXCELLENT, 0, 1, 2} },
	{2, {10, SCROLL_SCRY_KEY,		EXCELLENT, 0, 1, 2} },
	{2, {5,	 POTION_RESTOREMAGIC,	EXCELLENT, 0, 2, 4} },

	{3, {5, SCROLL_LITURGY,			EXCELLENT, 0, 1, 2} },
	{3, {2, POTION_EXTRAHEALING,	EXCELLENT, 0, 2, 4} },
	{3, {5, KEY_SILVER,				WORN,		0, 1, 2} },
	{3, {5, KEY_GOLD,				WORN,		0, 1, 2} }
};

void Player::PlayerMechanics_t::addFloorEvent(Player::PlayerMechanics_t::FloorEvents type, int level, int data)
{
	int value = data;
	value |= (level & 0xFF) << 8;
	floorEvents.push_back(std::make_pair((int)type, value));
}

void GenericGUIMenu::mailboxProcessReward(Uint32 mailbox, ItemType type, int bless, Uint32 appearance)
{
	static Uint32 rewardIndex = 0;

	Entity* mailboxEntity = uidToEntity(mailbox);
	BaronyRNG& rng = (mailboxEntity && mailboxEntity->entity_rng) ? *mailboxEntity->entity_rng : local_rng;

	if ( type == SCROLL_COUPON )
	{
		//int shopType = (appearance % NUM_SCROLL_COUPON_OPTIONS) / 3;
		//int discount = 1 + (appearance % NUM_SCROLL_COUPON_OPTIONS) % 3;
		int value = (appearance % NUM_SCROLL_COUPON_OPTIONS) & 0xFF;
		int floor = currentlevel + 1 + rng.rand() % 2;
		players[gui_player]->mechanics.addFloorEvent(Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_SHOP, floor, value);
		return;
	}

	if ( bless < 0 && rng.rand() % 4 == 0 )
	{
		int value = 0;
		int floor = currentlevel + 1 + rng.rand() % 4 == 0;
		players[gui_player]->mechanics.addFloorEvent(Player::PlayerMechanics_t::FloorEvents::FLOOR_EVENT_BOUNTY, floor, value);
		return;
	}

	if ( rewardIndex == 0 )
	{
		int highestIndex = 0;
		for ( int i = 0; i < MAXPLAYERS; ++i )
		{
			for ( auto uid : players[i]->mechanics.mailItems )
			{
				if ( (uid / 10000) >= highestIndex )
				{
					highestIndex = (uid / 10000);
				}
			}
		}
		rewardIndex = highestIndex + 1;
	}

	Uint32 parcelAppearance = rewardIndex * 10000;
	++rewardIndex;
	
	Uint32 rewardAmount = 0;
	rewardAmount = std::max(0, std::min(9, bless + 4)) * 1000;
	rewardAmount += (rng.rand() % 1000);
	parcelAppearance += rewardAmount;

	int delay = 0;
	if ( bless == 0 )
	{
		delay = rng.rand() % 4 == 0 ? 1 : 0;
	}
	while ( delay )
	{
		--delay;
		players[gui_player]->mechanics.mailItems.push_back(0);
	}
	players[gui_player]->mechanics.mailItems.push_back(parcelAppearance);
}


void item_ToolParcel(Item*& item, int player)
{
	if ( multiplayer == CLIENT )
	{
		strcpy((char*)net_packet->data, "PARC");
		SDLNet_Write32(static_cast<Uint32>(item->appearance), &net_packet->data[4]);
		net_packet->data[8] = clientnum;
		net_packet->address.host = net_server.host;
		net_packet->address.port = net_server.port;
		net_packet->len = 9;
		sendPacketSafe(net_sock, -1, net_packet, 0);
		consumeItem(item, player);
		return;
	}

	item_ToolParcelOpen(item->appearance, player);
	consumeItem(item, player);
}

static BaronyRNG parcel_rng;
static std::vector<Uint32> parcel_rng_indices(1000, 0);
void item_ToolParcelOpen(Uint32 appearance, int client)
{
	if ( client < 0 || client >= MAXPLAYERS )
	{
		return;
	}
	if ( !(players[client] && players[client]->entity) )
	{
		return;
	}

	int rewardAmount = appearance % 10000;
	int bless = (rewardAmount / 1000) - 4;
	if ( bless == -4 )
	{
		int damage = getSpellDamageFromID(SPELL_FIREBLAST, nullptr, nullptr, nullptr, 2.0);
		if ( Entity* aoe = createSpellExplosionArea(SPELL_FIREBLAST, nullptr, 
			players[client]->entity->x, players[client]->entity->y, players[client]->entity->z, 16.0, damage, nullptr) )
		{
		}
		return;
	}
	Uint32 pool = rewardAmount % 1000;

	BaronyRNG rng;
	Uint32 seed = parcel_rng_indices[pool];
	rng.seedBytes(&seed, sizeof(seed));

	std::vector<int> pools;
	int roll = 0;
	if ( bless == 1 )
	{
		roll = 10 + rng.rand() % 10; // 10-19
	}
	else if ( bless >= 2 )
	{
		roll = 16 + rng.rand() % 4;
	}
	else
	{
		roll = rng.rand() % 20;
	}


	switch ( roll )
	{
	case 0:
		pools.push_back(0);
		break;
	case 1:
	case 2:
	case 3:
		pools.push_back(0);
		pools.push_back(0);
		break;
	case 4:
	case 5:
	case 6:
		pools.push_back(0);
		pools.push_back(1);
		break;
	case 7:
	case 8:
	case 9:
		pools.push_back(0);
		pools.push_back(0);
		pools.push_back(1);
		break;
	case 10:
		pools.push_back(1);
		pools.push_back(1);
		break;
	case 11:
		pools.push_back(0);
		pools.push_back(1);
		pools.push_back(1);
		break;
	case 12:
		pools.push_back(1);
		pools.push_back(2);
		break;
	case 13:
		pools.push_back(2);
		pools.push_back(2);
		break;
	case 14:
		pools.push_back(0);
		pools.push_back(2);
		pools.push_back(2);
		break;
	case 15:
		pools.push_back(2);
		pools.push_back(3);
		break;
	case 16:
		pools.push_back(0);
		pools.push_back(2);
		pools.push_back(3);
		break;
	case 17:
		pools.push_back(3);
		pools.push_back(3);
		break;
	case 18:
		pools.push_back(0);
		pools.push_back(1);
		pools.push_back(3);
		break;
	case 19:
		pools.push_back(1);
		pools.push_back(2);
		pools.push_back(3);
		break;
	default:
		pools.push_back(0);
		break;
	}

	std::vector<Item*> generatedItems;
	std::vector<int> generatedGold;
	for ( auto& pool : pools )
	{
		if ( bless >= 2 )
		{
			if ( pool < 3 )
			{
				pool = std::min(3, pool + 1);
			}
			else if ( pool < 2 )
			{
				pool = std::min(2, pool + 1);
			}
		}
		if ( bless == 1 )
		{
			if ( pool < 2 )
			{
				pool = std::min(2, pool + 1);
			}
		}

		std::vector<unsigned int> chances;
		std::vector<unsigned int> indexes;
		int index = -1;
		for ( auto& reward : mailRewards )
		{
			++index;
			if ( reward.first == pool )
			{
				chances.push_back(reward.second.weight);
				indexes.push_back(index);
			}
		}
		if ( chances.size() && indexes.size() == chances.size() )
		{
			int pick = rng.discrete(chances.data(), chances.size());
			auto& item = mailRewards[indexes[pick]].second;
			int qty = item.countMin + (rng.rand() % std::max(1, (item.countMax - item.countMin)));
			if ( item.type == GEM_ROCK )
			{
				generatedGold.push_back(bless < 0 ? 3 : qty);
			}
			else
			{
				generatedItems.push_back(newItem(item.type, item.status, bless < 0 ? bless : item.beatitude, qty, rng.rand(), false, nullptr));
			}
		}
	}

	for ( auto item2 : generatedItems )
	{
		dropItem(item2, client, false, true);
		//int pickedUpCount = item2->count;
		//Item* item = itemPickup(client, item2);
		//if ( item )
		//{
		//	if ( players[client]->isLocalPlayer() )
		//	{
		//		// item is the new inventory stack for server, free the picked up items
		//		free(item2);
		//		int oldcount = item->count;
		//		item->count = pickedUpCount;
		//		//messagePlayer(i, MESSAGE_INTERACTION | MESSAGE_INVENTORY, Language::get(504), item->description());
		//		item->count = oldcount;
		//	}
		//	else
		//	{
		//		//messagePlayer(i, MESSAGE_INTERACTION | MESSAGE_INVENTORY, Language::get(504), item->description());
		//		free(item); // item is the picked up items (item == item2)
		//	}
		//}
	}

	if ( generatedItems.size() )
	{
		playSoundEntity(players[client]->entity, 35 + local_rng.rand() % 3, 64);
	}

	for ( auto gold : generatedGold )
	{
		Entity* entity = newEntity(gold < 5 ? 1379 : 130, 0, map.entities, nullptr); // 130 = goldbag model
		entity->sizex = 4;
		entity->sizey = 4;
		entity->x = players[client]->entity->x;
		entity->y = players[client]->entity->y;
		entity->goldAmount = gold; // amount
		entity->z = 0;
		entity->vel_x = (1.5 + .025 * (local_rng.rand() % 11)) * cos(players[client]->entity->yaw);
		entity->vel_y = (1.5 + .025 * (local_rng.rand() % 11)) * sin(players[client]->entity->yaw);
		entity->vel_z = (-40 - local_rng.rand() % 5) * .01;
		entity->yaw = (local_rng.rand() % 360) * PI / 180.0;
		entity->goldBouncing = 0;
		entity->flags[PASSABLE] = true;
		entity->flags[UPDATENEEDED] = true;
		entity->behavior = &actGoldBag;

	}

	if ( generatedGold.size() )
	{
		playSoundEntity(players[client]->entity, 242 + local_rng.rand() % 4, 64);
	}
	messagePlayer(client, MESSAGE_INVENTORY, Language::get(7549));
}

void Player::PlayerMechanics_t::initMailRewards()
{
	Uint32 seed = uniqueGameKey;
	if ( seed < (0xFFFFFFFF - 44) )
	{
		seed += 44;
	}
	else
	{
		seed -= 44;
	}
	parcel_rng.seedBytes(&seed, sizeof(seed));
	for ( int i = 0; i < 1000; ++i )
	{
		parcel_rng_indices[i] = parcel_rng.getU32();
	}
}

void item_ScrollCouponMessage(Uint32 appearance, int player)
{
	int shopType = (appearance % NUM_SCROLL_COUPON_OPTIONS) / 3;
	int discount = 1 + (appearance % NUM_SCROLL_COUPON_OPTIONS) % 3;
	messagePlayer(player, MESSAGE_WORLD | MESSAGE_INTERACTION, Language::get(7538),
		discount * 10, Language::get(184 + shopType));
}

void Player::PlayerMechanics_t::processMailOnLevelChange()
{
	if ( multiplayer != CLIENT )
	{
		size_t prevSize = mailQueued.size();
		mailQueued.clear();
		if ( mailItems.size() )
		{
			for ( int i = 0; i < mailItems.size() && mailQueued.size() < std::min((size_t)3, prevSize + 1); )
			{
				if ( mailItems[i] == 0 )
				{
					mailItems.erase(mailItems.begin() + i);
					continue;
				}
				mailQueued.push_back(mailItems[i]);
				++i;
			}
		}
	}
}

bool mailInboxFull(int player)
{
	if ( player >= 0 && player < MAXPLAYERS )
	{
		if ( players[player]->mechanics.mailClaimed > 2 )
		{
			return true;
		}
	}
	return false;
}

bool mailOutboxFull(int player)
{
	if ( player >= 0 && player < MAXPLAYERS )
	{
		if ( players[player]->mechanics.mailSent > 2 )
		{
			return true;
		}
	}
	return false;
}

void GenericGUIMenu::MailboxGui_t::closeMailMenu()
{
	const int playernum = parentGUI.getPlayer();
	auto& player = *players[playernum];

	if ( mailFrame )
	{
		mailFrame->setDisabled(true);
	}
	animx = 0.0;
	animTooltip = 0.0;

	animSendItem1 = 0.0;
	sendItem1Uid = 0;
	mailReceiveItem.type = POTION_EMPTY;
	recvItemUid = 0;
	animRecvItem = 0.0;
	animInvalidAction = 0.0;
	animInvalidActionTicks = 0;
	invalidActionType = INVALID_ACTION_NONE;

	isInteractable = false;
	bool wasOpen = bOpen;
	bOpen = false;
	bFirstTimeSnapCursor = false;
	if ( wasOpen )
	{
		if ( inputs.getUIInteraction(playernum)->selectedItem )
		{
			inputs.getUIInteraction(playernum)->selectedItem = nullptr;
			inputs.getUIInteraction(playernum)->toggleclick = false;
		}
		inputs.getUIInteraction(playernum)->selectedItemFromChest = 0;
	}
	if ( players[playernum]->GUI.activeModule == Player::GUI_t::MODULE_MAILBOX
		&& !players[playernum]->shootmode )
	{
		// reset to inventory mode if still hanging in alchemy GUI
		players[playernum]->hud.compactLayoutMode = Player::HUD_t::COMPACT_LAYOUT_INVENTORY;
		players[playernum]->GUI.activateModule(Player::GUI_t::MODULE_INVENTORY);
		if ( !inputs.getVirtualMouse(playernum)->draw_cursor )
		{
			players[playernum]->GUI.warpControllerToModule(false);
		}
	}
	clearItemDisplayed();
	itemRequiresTitleReflow = true;
	if ( mailFrame )
	{
		for ( auto f : mailFrame->getFrames() )
		{
			f->removeSelf();
		}
		mailSlotFrames.clear();
	}
	//notifications.clear();

	if ( multiplayer != CLIENT )
	{
		if ( Entity* mailbox = uidToEntity(parentGUI.mailboxEntityUid) )
		{
			mailbox->skill[6] = 0;
			serverUpdateEntitySkill(mailbox, 6);
		}
	}

	if ( multiplayer == CLIENT && parentGUI.mailboxEntityUid > 0 )
	{
		strcpy((char*)net_packet->data, "MBXC");
		net_packet->data[4] = clientnum;
		SDLNet_Write32(parentGUI.mailboxEntityUid, &net_packet->data[5]);
		net_packet->address.host = net_server.host;
		net_packet->address.port = net_server.port;
		net_packet->len = 9;
		sendPacketSafe(net_sock, -1, net_packet, 0);
	}
	parentGUI.mailboxEntityUid = 0;
	sendCallback = false;
	claimCallback = false;
}

int GenericGUIMenu::MailboxGui_t::heightOffsetWhenNotCompact = 150;
const int mailBaseWidth = 206;

void getInventoryItemMailboxAnimSlotPos(Frame* slotFrame, Player* player, int itemx, int itemy, int& outPosX, int& outPosY, int yOffset)
{
	outPosX = slotFrame->getSize().x + slotFrame->getParent()->getSize().x;
	outPosY = slotFrame->getSize().y + (player->inventoryUI.bCompactView ? 8 : 0) + yOffset;
	if ( itemy >= player->inventoryUI.DEFAULT_INVENTORY_SIZEY )
	{
		// backpack slots, add another offset.
		if ( auto invSlotsFrame = player->inventoryUI.frame->findFrame("inventory slots") )
		{
			outPosY += invSlotsFrame->getSize().h;
		}
	}
}

bool GenericGUIMenu::MailboxGui_t::mailGUIHasBeenCreated() const
{
	if ( mailFrame )
	{
		if ( !mailFrame->getFrames().empty() )
		{
			for ( auto f : mailFrame->getFrames() )
			{
				if ( !f->isToBeDeleted() )
				{
					return true;
				}
			}
			return false;
		}
		else
		{
			return false;
		}
	}
	return false;
}

void buttonMailUpdateSelectorOnHighlight(const int player, Button* button)
{
	if ( button->isHighlighted() )
	{
		players[player]->GUI.setHoveringOverModuleButton(Player::GUI_t::MODULE_MAILBOX);
		if ( players[player]->GUI.activeModule != Player::GUI_t::MODULE_MAILBOX )
		{
			players[player]->GUI.activateModule(Player::GUI_t::MODULE_MAILBOX);
		}
		SDL_Rect pos = button->getAbsoluteSize();
		// make sure to adjust absolute size to camera viewport
		pos.x -= players[player]->camera_virtualx1();
		pos.y -= players[player]->camera_virtualy1();
		players[player]->hud.setCursorDisabled(false);
		players[player]->hud.updateCursorAnimation(pos.x - 1, pos.y - 1, pos.w, pos.h, inputs.getVirtualMouse(player)->draw_cursor);
	}
}

void GenericGUIMenu::MailboxGui_t::openMailMenu()
{
	const int playernum = parentGUI.getPlayer();
	auto player = players[playernum];

	if ( mailFrame )
	{
		bool wasDisabled = mailFrame->isDisabled();
		mailFrame->setDisabled(false);
		if ( wasDisabled )
		{
			//notifications.clear();
			animx = 0.0;
			animTooltip = 0.0;
			isInteractable = false;
			bFirstTimeSnapCursor = false;
		}
		selectMailSlot(MAIL_SLOT_SEND, 0);
		player->hud.compactLayoutMode = Player::HUD_t::COMPACT_LAYOUT_INVENTORY;
		player->inventory_mode = INVENTORY_MODE_ITEM;
		bOpen = true;
	}
	if ( inputs.getUIInteraction(playernum)->selectedItem )
	{
		inputs.getUIInteraction(playernum)->selectedItem = nullptr;
		inputs.getUIInteraction(playernum)->toggleclick = false;
	}
	inputs.getUIInteraction(playernum)->selectedItemFromChest = 0;
	clearItemDisplayed();
	sendCallback = false;
	claimCallback = false;
}

void GenericGUIMenu::MailboxGui_t::updateMailMenu()
{
	const int playernum = parentGUI.getPlayer();
	auto player = players[playernum];

	if ( !player->isLocalPlayer() )
	{
		closeMailMenu();
		return;
	}

	Entity* mailboxStation = nullptr;
	if ( bOpen )
	{
		if ( parentGUI.mailboxEntityUid != 0 )
		{
			mailboxStation = uidToEntity(parentGUI.mailboxEntityUid);
			if ( !mailboxStation )
			{
				parentGUI.closeGUI();
				return;
			}
		}

		if ( mailboxStation )
		{
			if ( player->entity && (entityDist(player->entity, mailboxStation) > TOUCHRANGE) )
			{
				parentGUI.closeGUI();
				return;
			}
		}
	}

	if ( !mailFrame )
	{
		return;
	}

	mailFrame->setSize(SDL_Rect{ players[playernum]->camera_virtualx1(),
		players[playernum]->camera_virtualy1(),
		mailBaseWidth,
		players[playernum]->camera_virtualHeight() });

	if ( !mailFrame->isDisabled() && bOpen )
	{
		if ( !mailGUIHasBeenCreated() )
		{
			createMailMenu();
		}

		const real_t fpsScale = getFPSScale(50.0); // ported from 50Hz
		real_t setpointDiffX = fpsScale * std::max(.01, (1.0 - animx)) / 2.0;
		animx += setpointDiffX;
		animx = std::min(1.0, animx);
		if ( animx >= .9999 )
		{
			if ( !bFirstTimeSnapCursor )
			{
				bFirstTimeSnapCursor = true;
				if ( !inputs.getUIInteraction(playernum)->selectedItem
					&& player->GUI.activeModule == Player::GUI_t::MODULE_MAILBOX )
				{
					//warpMouseToSelectedAlchemyItem(nullptr, (Inputs::SET_CONTROLLER));
				}
			}
			isInteractable = true;
		}
	}
	else
	{
		animx = 0.0;
		animTooltip = 0.0;
		isInteractable = false;
	}

	auto mailFramePos = mailFrame->getSize();
	if ( player->inventoryUI.inventoryPanelJustify == Player::PANEL_JUSTIFY_LEFT )
	{
		if ( !player->inventoryUI.bCompactView )
		{
			const int fullWidth = mailFramePos.w + 210; // inventory width 210
			mailFramePos.x = -mailFramePos.w + animx * fullWidth;
			if ( player->bUseCompactGUIWidth() )
			{
				if ( player->inventoryUI.slideOutPercent >= .0001 )
				{
					isInteractable = false;
				}
				mailFramePos.x -= player->inventoryUI.slideOutWidth * player->inventoryUI.slideOutPercent;
			}
		}
		else
		{
			if ( player->bAlignGUINextToInventoryCompact() )
			{
				const int fullWidth = mailFramePos.w + 210; // inventory width 210
				mailFramePos.x = -mailFramePos.w + animx * fullWidth;
			}
			else
			{
				mailFramePos.x = player->camera_virtualWidth() - animx * mailFramePos.w;
			}
			if ( player->bUseCompactGUIWidth() )
			{
				if ( player->inventoryUI.slideOutPercent >= .0001 )
				{
					isInteractable = false;
				}
				mailFramePos.x -= -player->inventoryUI.slideOutWidth * player->inventoryUI.slideOutPercent;
			}
		}
	}
	else if ( player->inventoryUI.inventoryPanelJustify == Player::PANEL_JUSTIFY_RIGHT )
	{
		if ( !player->inventoryUI.bCompactView )
		{
			const int fullWidth = mailFramePos.w + 210; // inventory width 210
			mailFramePos.x = player->camera_virtualWidth() - animx * fullWidth;
			if ( player->bUseCompactGUIWidth() )
			{
				if ( player->inventoryUI.slideOutPercent >= .0001 )
				{
					isInteractable = false;
				}
				mailFramePos.x -= -player->inventoryUI.slideOutWidth * player->inventoryUI.slideOutPercent;
			}
		}
		else
		{
			if ( player->bAlignGUINextToInventoryCompact() )
			{
				const int fullWidth = mailFramePos.w + 210; // inventory width 210
				mailFramePos.x = player->camera_virtualWidth() - animx * fullWidth;
			}
			else
			{
				mailFramePos.x = -mailFramePos.w + animx * mailFramePos.w;
			}
			if ( player->bUseCompactGUIWidth() )
			{
				if ( player->inventoryUI.slideOutPercent >= .0001 )
				{
					isInteractable = false;
				}
				mailFramePos.x -= player->inventoryUI.slideOutWidth * player->inventoryUI.slideOutPercent;
				mailFramePos.w = player->camera_virtualWidth();
			}
		}
	}

	int mailItemAnimOffsetY = 0; // all animations tested at heightOffsetWhenNotCompact = 200, so needs offset
	if ( !player->bUseCompactGUIHeight() && !player->bUseCompactGUIWidth() )
	{
		mailFramePos.y = heightOffsetWhenNotCompact;
		mailItemAnimOffsetY = 200 - heightOffsetWhenNotCompact;
	}
	else
	{
		mailFramePos.y = 0;
	}

	if ( !mailGUIHasBeenCreated() )
	{
		return;
	}

	auto baseFrame = mailFrame->findFrame("mail base");
	baseFrame->setDisabled(false);
	if ( auto baseFrameImg = baseFrame->findImage("mail base img") )
	{
		if ( mailboxStation && mailboxStation->sprite == 1619 )
		{
			baseFrameImg->path = "*#images/ui/Shrines/pillar_box/PillarBox_Base_02.png";
		}
		else
		{
			baseFrameImg->path = "*#images/ui/Shrines/pillar_box/PillarBox_Base_00.png";
		}
	}

	mailFrame->setSize(mailFramePos);

	SDL_Rect baseFramePos = baseFrame->getSize();
	baseFramePos.x = 0;
	baseFramePos.w = mailBaseWidth;
	baseFrame->setSize(baseFramePos);

	mailFramePos.h = baseFramePos.y + baseFramePos.h;
	if ( animx >= .9999 )
	{
		baseFramePos.x += mailFramePos.x;
		mailFramePos.w += mailFramePos.x;
		mailFramePos.w = std::min(player->camera_virtualWidth(), mailFramePos.w);
		mailFramePos.x = 0;
		baseFrame->setSize(baseFramePos);
	}
	mailFrame->setSize(mailFramePos);

	/*if ( bOpen )
	{
		for ( int x = 0; x < MAX_ALCH_X; ++x )
		{
			for ( int y = 0; y < MAX_ALCH_Y; ++y )
			{
				if ( auto slotFrame = getMailSlotFrame(x, y) )
				{
					slotFrame->setDisabled(true);
				}
			}
		}
	}*/

	/*if ( animx >= 0.999 )
	{
		SDL_Rect recipePos = recipesFrame->getSize();
		if ( !player->inventoryUI.bCompactView )
		{
			if ( player->inventoryUI.inventoryPanelJustify == Player::PANEL_JUSTIFY_LEFT )
			{
				alchFramePos.w += recipePos.w;
				alchFrame->setSize(alchFramePos);
			}
		}
		else
		{
			if ( player->inventoryUI.inventoryPanelJustify == Player::PANEL_JUSTIFY_LEFT
				&& player->bAlignGUINextToInventoryCompact() )
			{
				alchFramePos.w += recipePos.w;
				alchFrame->setSize(alchFramePos);
			}
		}
	}*/

	/*if ( auto emptyBottleFrame = baseFrame->findFrame("empty bottles") )
	{
		emptyBottleFrame->setUserData(&GAMEUI_FRAMEDATA_ALCHEMY_RECIPE_ENTRY);
		if ( currentView == ALCHEMY_VIEW_BREW || currentView == ALCHEMY_VIEW_RECIPES )
		{
			updateSlotFrameFromItem(emptyBottleFrame, &emptyBottleCount);
		}
		else
		{
			updateSlotFrameFromItem(emptyBottleFrame, &torchCount);
			if ( torchCount.count < 0 )
			{
				auto spriteImageFrame = emptyBottleFrame->findFrame("item sprite frame");
				auto spriteImage = spriteImageFrame->findImage("item sprite img");
				spriteImage->path = "*#images/ui/Alchemy/Campfire.png";
			}
		}
	}*/

	static ConsoleVariable<int> cvar_mail_send_item_destx1("/mail_send_item_destx1", 40);
	static ConsoleVariable<int> cvar_mail_send_item_desty1("/mail_send_item_desty1", 102);
	animSendItem1DestX = baseFrame->getSize().x + *cvar_mail_send_item_destx1;
	animSendItem1DestY = baseFrame->getSize().y + *cvar_mail_send_item_desty1;

	static ConsoleVariable<int> cvar_mail_recv_item_destx1("/mail_recv_item_destx1", 40);
	static ConsoleVariable<int> cvar_mail_recv_item_desty1("/mail_recv_item_desty1", 258);
	animRecvItemStartX = baseFrame->getSize().x + *cvar_mail_recv_item_destx1;
	animRecvItemStartY = baseFrame->getSize().y + *cvar_mail_recv_item_desty1;

	{
		const real_t fpsScale = getFPSScale(50.0); // ported from 50Hz
		real_t setpointDiffX = fpsScale * std::max(.05, (animRecvItem)) / 3.0;
		animRecvItem -= setpointDiffX;
		animRecvItem = std::max(0.0, animRecvItem);
	}

	auto animSendItem1Frame = getMailSlotFrame(MAIL_SLOT_SEND, 0);
	animSendItem1Frame->setDisabled(true);
	Item* mailSendItem1 = nullptr;

	{
		const real_t fpsScale = getFPSScale(50.0); // ported from 50Hz
		real_t setpointDiffX = fpsScale * std::max(.05, (animSendItem1)) / 3.0;
		animSendItem1 -= setpointDiffX;
		animSendItem1 = std::max(0.0, animSendItem1);
	}
	if ( sendItem1Uid != 0 )
	{
		if ( mailSendItem1 = uidToItem(sendItem1Uid) )
		{
			if ( !mailSendItem1->identified || itemIsEquipped(mailSendItem1, playernum)
				|| mailSendItem1->status == BROKEN )
			{
				mailSendItem1 = nullptr; // if this got unidentified somehow, remove it
				sendItem1Uid = 0;
				animSendItem1 = 0.0;
			}
			else
			{
				animSendItem1Frame->setDisabled(false);
				if ( animSendItem1 < 0.001 )
				{
					animSendItem1Frame->setUserData(nullptr);
				}
				else
				{
					animSendItem1Frame->setUserData(&GAMEUI_FRAMEDATA_ANIMATING_ITEM);
				}
				//if ( potionResultUid == potion1Uid && animPotionResult > 0.001 ) // we're animating to this potion
				//{
				//	animPotion1Frame->setUserData(&GAMEUI_FRAMEDATA_ALCHEMY_ITEM);
				//	int oldCount = potion1Item->count;
				//	potion1Item->count = std::max(0, potion1Item->count - animPotionResultCount);
				//	updateSlotFrameFromItem(animPotion1Frame, potion1Item);
				//	potion1Item->count = oldCount;
				//}
				//else
				//{
				//	if ( alchemyMissingIngredientQty(potion1Item) )
				//	{
				//		if ( animPotion1 < 0.001 )
				//		{
				//			animPotion1Frame->setUserData(&GAMEUI_FRAMEDATA_ALCHEMY_MISSING_QTY);
				//		}
				//	}
				//}
				int oldCount = mailSendItem1->count;
				mailSendItem1->count = 1;
				updateSlotFrameFromItem(animSendItem1Frame, mailSendItem1);
				mailSendItem1->count = oldCount;
			}
		}
	}
	auto animSendItem1Pos = animSendItem1Frame->getSize();
	animSendItem1Pos.x = animSendItem1StartX + (1.0 - animSendItem1) * (animSendItem1DestX - animSendItem1StartX);
	animSendItem1Pos.y = animSendItem1StartY + (1.0 - animSendItem1) * (animSendItem1DestY - animSendItem1StartY);
	animSendItem1Frame->setSize(animSendItem1Pos);

	auto recvItemFrame = getMailSlotFrame(MAIL_SLOT_RECV, 0);
	recvItemFrame->setDisabled(true);

	mailReceiveItem.type = POTION_EMPTY;
	bool hasMail = false;
	// mail check
	{
		if ( multiplayer == CLIENT )
		{
			if ( player->mechanics.mailItems.size() )
			{
				for ( auto mail : player->mechanics.mailItems )
				{
					if ( mail != 0 )
					{
						hasMail = true;
						break;
					}
				}
				player->mechanics.mailQueued.clear();
				if ( hasMail )
				{
					player->mechanics.mailQueued.push_back(player->mechanics.mailItems.front());
				}
			}
		}
		else
		{
			if ( player->mechanics.mailItems.size() == 0 )
			{
				player->mechanics.mailQueued.clear();
			}
			if ( player->mechanics.mailQueued.size() && player->mechanics.mailQueued.front() != 0 )
			{
				hasMail = true;
			}
		}
		if ( mailboxStation )
		{
			if ( mailInboxFull(parentGUI.gui_player) )
			{
				// locked out, claimed item
				hasMail = false;
			}
		}

		if ( hasMail )
		{
			mailReceiveItem.type = TOOL_PARCEL;
			mailReceiveItem.appearance = player->mechanics.mailQueued.size() ? player->mechanics.mailQueued.front() : 0;
			mailReceiveItem.status = WORN;
			mailReceiveItem.count = 1;
			mailReceiveItem.beatitude = 0;
			mailReceiveItem.identified = true;
		}
	}

	{
		if ( animRecvItem < 0.001 )
		{
			if ( auto item = uidToItem(recvItemUid) )
			{
				if ( auto slotFrame = player->inventoryUI.getInventorySlotFrame(item->x, item->y) )
				{
					// one-off update to prevent a blank frame
					slotFrame->setUserData(nullptr);
					updateSlotFrameFromItem(slotFrame, item);
				}
			}
			recvItemUid = 0;
		}
	}
	auto animRecvItemPos = recvItemFrame->getSize();
	if ( recvItemUid == 0 )
	{
		animRecvItemPos.x = animRecvItemStartX;
		animRecvItemPos.y = animRecvItemStartY;
	}
	else
	{
		animRecvItemPos.x = animRecvItemStartX + (1.0 - animRecvItem) * (animRecvItemDestX - animRecvItemStartX);
		animRecvItemPos.y = animRecvItemStartY + (1.0 - animRecvItem) * (animRecvItemDestY - animRecvItemStartY);
	}
	recvItemFrame->setSize(animRecvItemPos);
	recvItemFrame->setOpacity(100.0);
	if ( recvItemUid != 0 )
	{
		if ( auto item = uidToItem(recvItemUid) )
		{
			recvItemFrame->setDisabled(false);
			int oldCount = item->count;
			item->count = 1;
			recvItemFrame->setUserData(&GAMEUI_FRAMEDATA_ANIMATING_ITEM);
			updateSlotFrameFromItem(recvItemFrame, item);
			if ( animRecvItem < .25 && itemIsEquipped(item, playernum) )
			{
				recvItemFrame->setOpacity(100.0 * (animRecvItem / .25));
			}
			item->count = oldCount;
		}
	}
	else if ( mailReceiveItem.type != POTION_EMPTY )
	{
		recvItemFrame->setDisabled(false);
		recvItemFrame->setUserData(nullptr);
		updateSlotFrameFromItem(recvItemFrame, &mailReceiveItem);
	}

	if ( !bOpen )
	{
		return;
	}

	if ( !parentGUI.isGUIOpen()
		|| parentGUI.guiType != GUICurrentType::GUI_TYPE_MAILBOX
		|| !stats[playernum]
		|| stats[playernum]->HP <= 0
		|| !player->entity
		|| player->shootmode )
	{
		closeMailMenu();
		return;
	}

	if ( player->entity && player->entity->isBlind() )
	{
		messagePlayer(playernum, MESSAGE_MISC, Language::get(4159));
		parentGUI.closeGUI();
		return; // I can't see!
	}

	/*if ( keystatus[SDLK_B] && enableDebugKeys )
	{
		keystatus[SDLK_B] = 0;
		notifications.push_back(std::make_pair(ticks, AlchNotification_t("Wow a title!", "This is a body", "items/images/Alembic.png")));
	}*/
	//auto notificationFrame = alchFrame->findFrame("notification");
	//notificationFrame->setDisabled(true);
	//if ( !notifications.empty() )
	//{
	//	auto& n = notifications.front();
	//	SDL_Rect notifPos = notificationFrame->getSize();
	//	if ( (player->inventoryUI.inventoryPanelJustify == Player::PanelJustify_t::PANEL_JUSTIFY_LEFT
	//		&& !player->inventoryUI.bCompactView)
	//		|| (player->inventoryUI.inventoryPanelJustify == Player::PanelJustify_t::PANEL_JUSTIFY_RIGHT
	//			&& player->inventoryUI.bCompactView) )
	//	{
	//		notifPos.x = baseFrame->getSize().x + baseFrame->getSize().w - notifPos.w * (1.0 - n.second.animx);
	//	}
	//	else
	//	{
	//		notifPos.x = baseFrame->getSize().x - notifPos.w * (n.second.animx);
	//	}
	//	notifPos.y = 4;
	//	notificationFrame->setSize(notifPos);
	//	notificationFrame->setOpacity(100.0 * n.second.animx);
	//	notificationFrame->setDisabled(false);

	//	auto notifTitle = notificationFrame->findField("notif title");
	//	notifTitle->setText(n.second.title.c_str());
	//	auto notifBody = notificationFrame->findField("notif body");
	//	notifBody->setText(n.second.body.c_str());
	//	auto notifIcon = notificationFrame->findImage("notif icon");
	//	notifIcon->path = n.second.img;

	//	if ( n.second.state == 0 )
	//	{
	//		const real_t fpsScale = getFPSScale(50.0); // ported from 50Hz
	//		real_t setpointDiffX = fpsScale * std::max(.01, (1.0 - n.second.animx)) / 2.0;
	//		n.second.animx += setpointDiffX;
	//		n.second.animx = std::min(1.0, n.second.animx);
	//		if ( n.second.animx >= 0.999 )
	//		{
	//			n.second.state = 1;
	//			n.first = ticks;
	//		}
	//	}
	//	else if ( n.second.state == 1 )
	//	{
	//		if ( ticks - n.first > TICKS_PER_SECOND * 3 )
	//		{
	//			n.second.state = 2;
	//		}
	//	}
	//	else if ( n.second.state == 2 )
	//	{
	//		const real_t fpsScale = getFPSScale(50.0); // ported from 50Hz
	//		real_t setpointDiffX = fpsScale * std::max(.05, (n.second.animx)) / 3.0;
	//		n.second.animx -= setpointDiffX;
	//		n.second.animx = std::max(0.0, n.second.animx);
	//		if ( n.second.animx <= 0.001 )
	//		{
	//			n.second.state = 3;
	//			notifications.erase(notifications.begin());
	//		}
	//	}
	//}

	// alembic status
	{
		auto mailTitle = baseFrame->findField("mail title");
		if ( mailboxStation )
		{
			mailTitle->setText(Language::get(6983));
		}
		else
		{
			mailTitle->setText("");
		}

		SDL_Rect textPos{ 0, 21 + 28, baseFrame->getSize().w, 24 };
		textPos.y -= 14;
		mailTitle->setSize(textPos);
	}

	bool usingGamepad = inputs.hasController(playernum) && !inputs.getVirtualMouse(playernum)->draw_cursor;

	{
		// close btn
		auto closeBtn = baseFrame->findButton("close mail button");
		auto closeGlyph = baseFrame->findImage("close mail glyph");
		closeBtn->setDisabled(true);
		closeGlyph->disabled = true;
		if ( inputs.getVirtualMouse(playernum)->draw_cursor )
		{
			closeBtn->setDisabled(!isInteractable);
			if ( isInteractable )
			{
				buttonMailUpdateSelectorOnHighlight(playernum, closeBtn);
			}
		}
		else if ( closeBtn->isSelected() )
		{
			closeBtn->deselect();
		}
		if ( closeBtn->isDisabled() && usingGamepad && sendItem1Uid == 0 )
		{
			closeGlyph->path = Input::inputs[playernum].getGlyphPathForBinding("MenuCancel");
			if ( auto imgGet = Image::get(closeGlyph->path.c_str()) )
			{
				closeGlyph->pos.w = imgGet->getWidth();
				closeGlyph->pos.h = imgGet->getHeight();
				closeGlyph->disabled = false;
			}

			closeGlyph->pos.x = closeBtn->getSize().x - closeGlyph->pos.w;
			closeGlyph->pos.y = closeBtn->getSize().y + closeBtn->getSize().h / 2 - closeGlyph->pos.h / 2;
			if ( closeGlyph->pos.y % 2 == 1 )
			{
				++closeGlyph->pos.y;
			}
		}


	}
	{
		auto sendBtn = baseFrame->findButton("send mail button");
		auto sendGlyph = baseFrame->findImage("send mail glyph");
		sendBtn->setDisabled(true);
		sendGlyph->disabled = true;
		if ( inputs.getVirtualMouse(playernum)->draw_cursor )
		{
			if ( sendItem1Uid != 0 && isInteractable )
			{
				sendBtn->setDisabled(false);
				sendBtn->setTextColor(makeColor(255, 255, 255, 255));
				buttonMailUpdateSelectorOnHighlight(playernum, sendBtn);
			}
			else
			{
				sendBtn->setTextColor(hudColors.characterSheetFaintText);
			}
		}
		else if ( sendBtn->isSelected() )
		{
			sendBtn->deselect();
		}
	}
	{
		auto recvBtn = baseFrame->findButton("recv mail button");
		auto recvGlyph = baseFrame->findImage("recv mail glyph");

		recvBtn->setDisabled(true);
		recvGlyph->disabled = true;
		if ( inputs.getVirtualMouse(playernum)->draw_cursor )
		{
			if ( isInteractable && hasMail )
			{
				recvBtn->setDisabled(false);
				recvBtn->setTextColor(makeColor(255, 255, 255, 255));
				buttonMailUpdateSelectorOnHighlight(playernum, recvBtn);
			}
			else
			{
				recvBtn->setTextColor(hudColors.characterSheetFaintText);
			}
		}
		else if ( recvBtn->isSelected() )
		{
			recvBtn->deselect();
			if ( hasMail )
			{
				recvBtn->setTextColor(makeColor(255, 255, 255, 255));
			}
			else
			{
				recvBtn->setTextColor(hudColors.characterSheetFaintText);
			}
		}
	}

	//{
	//	stationCookBtn->setDisabled(true);
	//	//recipeGlyph->disabled = true;
	//	if ( inputs.getVirtualMouse(playernum)->draw_cursor && !stationCookBtn->isInvisible() )
	//	{
	//		stationCookBtn->setDisabled(!isInteractable);
	//		if ( isInteractable )
	//		{
	//			buttonAlchemyUpdateSelectorOnHighlight(playernum, stationCookBtn);
	//		}
	//	}
	//	else if ( stationCookBtn->isSelected() )
	//	{
	//		stationCookBtn->deselect();
	//	}

	//	stationToggleGlyph->disabled = true;
	//	if ( stationCookBtn->isDisabled() && usingGamepad && !stationCookBtn->isInvisible() )
	//	{
	//		stationToggleGlyph->path = Input::inputs[playernum].getGlyphPathForBinding("MenuPageLeft");
	//		if ( auto imgGet = Image::get(stationToggleGlyph->path.c_str()) )
	//		{
	//			stationToggleGlyph->pos.w = imgGet->getWidth();
	//			stationToggleGlyph->pos.h = imgGet->getHeight();
	//			stationToggleGlyph->disabled = false;
	//		}
	//		stationToggleGlyph->pos.x = stationCookBtn->getSize().x - stationToggleGlyph->pos.w - 12;
	//		if ( stationToggleGlyph->pos.x % 2 == 1 )
	//		{
	//			++stationToggleGlyph->pos.x;
	//		}
	//		stationToggleGlyph->pos.y = stationCookBtn->getSize().y + stationCookBtn->getSize().h - 6;
	//	}

	//	stationToggleGlyph2->disabled = true;
	//	if ( stationCookBtn->isDisabled() && usingGamepad && !stationCookBtn->isInvisible() )
	//	{
	//		stationToggleGlyph2->path = Input::inputs[playernum].getGlyphPathForBinding("MenuPageRight");
	//		if ( auto imgGet = Image::get(stationToggleGlyph2->path.c_str()) )
	//		{
	//			stationToggleGlyph2->pos.w = imgGet->getWidth();
	//			stationToggleGlyph2->pos.h = imgGet->getHeight();
	//			stationToggleGlyph2->disabled = false;
	//		}
	//		stationToggleGlyph2->pos.x = stationCookBtn->getSize().x + stationCookBtn->getSize().w + 12;
	//		if ( stationToggleGlyph2->pos.x % 2 == 1 )
	//		{
	//			++stationToggleGlyph2->pos.x;
	//		}
	//		stationToggleGlyph2->pos.y = stationCookBtn->getSize().y + stationCookBtn->getSize().h - 6;
	//	}
	//}

	Uint32 negativeColor = hudColors.characterSheetRed;
	Uint32 neutralColor = hudColors.characterSheetLightNeutral;
	Uint32 positiveColor = hudColors.characterSheetGreen;
	Uint32 secondaryPositiveColor = hudColors.characterSheetHighlightText;
	Uint32 defaultPromptColor = makeColor(255, 255, 255, 255);

	auto itemDisplayTooltip = baseFrame->findFrame("mail display tooltip");
	itemDisplayTooltip->setDisabled(false);
	auto displayItemName = itemDisplayTooltip->findField("item display name");
	auto displayItemTextImg = itemDisplayTooltip->findImage("item text img");
	const int displayItemTextImgBaseX = 0;
	displayItemTextImg->pos.x = displayItemTextImgBaseX;
	displayItemTextImg->pos.y = 0;
	SDL_Rect displayItemNamePos{ displayItemTextImg->pos.x + 8, displayItemTextImg->pos.y - 4, 170, displayItemName->getSize().h };
	displayItemName->setSize(displayItemNamePos);

	SDL_Rect tooltipPos = itemDisplayTooltip->getSize();
	tooltipPos.w = 186;
	tooltipPos.h = baseFrame->getSize().h - 100;
	tooltipPos.y = 152;
	tooltipPos.x = 10;// 18 - (tooltipPos.w + 18) * (1.0 - animTooltip);
	itemDisplayTooltip->setSize(tooltipPos);

	bool modifierPressed = false;
	if ( usingGamepad && Input::inputs[playernum].binary("MenuPageLeftAlt") )
	{
		modifierPressed = true;
	}
	else if ( inputs.bPlayerUsingKeyboardControl(playernum)
		&& (keystatus[SDLK_LSHIFT] || keystatus[SDLK_RSHIFT]) )
	{
		modifierPressed = true;
	}

	/*auto brewBtn = baseFrame->findButton("brew button");
	auto brewGlyph = baseFrame->findImage("brew glyph");
	brewBtn->setDisabled(true);
	brewGlyph->disabled = true;
	if ( inputs.getVirtualMouse(playernum)->draw_cursor )
	{
		brewBtn->setText(Language::get(4175));
		if ( (potion1Uid != 0 || potion2Uid != 0) && isInteractable )
		{
			brewBtn->setDisabled(false);
			brewBtn->setTextColor(makeColor(255, 255, 255, 255));
			buttonAlchemyUpdateSelectorOnHighlight(playernum, brewBtn);
		}
		else
		{
			brewBtn->setTextColor(hudColors.characterSheetFaintText);
		}
	}
	else if ( brewBtn->isSelected() )
	{
		brewBtn->deselect();
	}
	if ( usingGamepad && !inputs.getVirtualMouse(playernum)->draw_cursor )
	{
		if ( potionResultFrame->isDisabled() || alchemyMissingIngredientQty(nullptr) )
		{
			brewBtn->setTextColor(hudColors.characterSheetFaintText);
		}
		else
		{
			brewBtn->setTextColor(makeColor(255, 255, 255, 255));
		}
		if ( currentView == ALCHEMY_VIEW_COOK || currentView == ALCHEMY_VIEW_RECIPES_COOK )
		{
			brewBtn->setText(Language::get(6773));
		}
		else
		{
			brewBtn->setText(Language::get(4178));
		}
		brewBtn->setDisabled(true);
		if ( !potionResultFrame->isDisabled() && !alchemyMissingIngredientQty(nullptr) )
		{
			brewGlyph->path = Input::inputs[playernum].getGlyphPathForBinding("MenuAlt2");
			if ( auto imgGet = Image::get(brewGlyph->path.c_str()) )
			{
				brewGlyph->pos.w = imgGet->getWidth();
				brewGlyph->pos.h = imgGet->getHeight();
				brewGlyph->disabled = false;
			}
			brewGlyph->pos.x = brewBtn->getSize().x + brewBtn->getSize().w - 16;
			if ( brewGlyph->pos.x % 2 == 1 )
			{
				++brewGlyph->pos.x;
			}
			brewGlyph->pos.y = brewBtn->getSize().y + brewBtn->getSize().h - 16;
		}
	}*/

	bool inventoryControlActive = player->bControlEnabled
		&& !gamePaused
		&& !player->usingCommand()
		&& !player->GUI.isDropdownActive();

	if ( isInteractable && !inputs.getUIInteraction(playernum)->selectedItem
		&& inventoryControlActive
		&& player->GUI.bModuleAccessibleWithMouse(Player::GUI_t::MODULE_MAILBOX)
		&& player->GUI.bActiveModuleUsesInventory()
		&& player->GUI.activeModule == Player::GUI_t::MODULE_MAILBOX )
	{
		if ( getSelectedMailSlotX() >= MAIL_SLOT_RECV && getSelectedMailSlotX() < 0
			&& getSelectedMailSlotY() == 0 )
		{
			if ( auto slotFrame = getMailSlotFrame(getSelectedMailSlotX(), getSelectedMailSlotY()) )
			{
				if ( !slotFrame->isDisabled() && slotFrame->capturesMouse() )
				{
					switch ( getSelectedMailSlotX() )
					{
					case MAIL_SLOT_SEND:
						setItemDisplayNameAndPrice(mailSendItem1, false);
						break;
					case MAIL_SLOT_RECV:
						setItemDisplayNameAndPrice(&mailReceiveItem, true);
						break;
					default:
						break;
					}
				}
			}
		}
	}

	auto activateSelectionGlyph = mailFrame->findImage("activate glyph");
	auto activateSelectionPrompt = mailFrame->findField("activate prompt");
	if ( !strcmp(activateSelectionPrompt->getText(), "") )
	{
		activateSelectionGlyph->disabled = true;
		activateSelectionPrompt->setDisabled(true);
	}

	if ( itemActionType == MAIL_ACTION_OK )
	{
		animInvalidAction = 0.0;
		animInvalidActionTicks = 0;
	}
	else
	{
		// shaking feedback for invalid action
		// constant decay for animation
		const real_t fpsScale = getFPSScale(50.0); // ported from 50Hz
		real_t setpointDiffX = fpsScale * 1.0 / 25.0;
		animInvalidAction -= setpointDiffX;
		animInvalidAction = std::max(0.0, animInvalidAction);
	}

	if ( itemType != -1 && itemDesc.size() > 1 )
	{
		if ( isInteractable )
		{
			//const real_t fpsScale = getFPSScale(50.0); // ported from 50Hz
			//real_t setpointDiffX = fpsScale * std::max(.01, (1.0 - animTooltip)) / 2.0;
			//animTooltip += setpointDiffX;
			//animTooltip = std::min(1.0, animTooltip);
			animTooltip = 1.0;
			animTooltipTicks = ticks;
		}

		itemDisplayTooltip->setDisabled(false);

		{
			// item name + text bg
			displayItemName->setVJustify(Field::justify_t::CENTER);
			displayItemName->setHJustify(Field::justify_t::CENTER);
			if ( itemRequiresTitleReflow )
			{
				displayItemName->setText(itemDesc.c_str());
				displayItemName->reflowTextToFit(0);

				if ( displayItemName->getNumTextLines() > 2 || true )
				{
					auto pos = displayItemName->getSize();
					pos.h = 74;
					displayItemName->setSize(pos);
					displayItemTextImg->path = "*#images/ui/Alchemy/Alchemy_LabelName_3Row_00.png";
					displayItemTextImg->pos.h = 64;
				}
				else
				{
					auto pos = displayItemName->getSize();
					pos.h = 50;
					displayItemName->setSize(pos);
					displayItemTextImg->path = "*#images/ui/Alchemy/Alchemy_LabelName_2Row_00.png";
					displayItemTextImg->pos.h = 42;
				}
				if ( displayItemName->getNumTextLines() > 3 )
				{
					// more than 2 lines, append ...
					std::string copiedName = displayItemName->getText();
					auto lastNewline = copiedName.find_last_of('\n');
					copiedName = copiedName.substr(0U, lastNewline);
					copiedName += "...";
					displayItemName->setText(copiedName.c_str());
					displayItemName->reflowTextToFit(0);
					if ( displayItemName->getNumTextLines() > 3 )
					{
						// ... doesn't fit, replace last 3 characters with ...
						copiedName = copiedName.substr(0U, copiedName.size() - 6);
						copiedName += "...";
						displayItemName->setText(copiedName.c_str());
						displayItemName->reflowTextToFit(0);
					}
				}

				// do highlights
				displayItemName->clearWordsToHighlight();
				std::string str = displayItemName->getText();
				displayItemName->setTextColor(hudColors.characterSheetLightNeutral);
				int wordIndex = 0;
				bool prevCharWasWordSeparator = false;
				int numLines = 0;
				//for ( size_t c = 0; c < str.size(); ++c )
				//{
				//	if ( str[c] == '\n' )
				//	{
				//		wordIndex = -1;
				//		++numLines;
				//		prevCharWasWordSeparator = true;
				//		continue;
				//	}

				//	if ( prevCharWasWordSeparator && !charIsWordSeparator(str[c]) )
				//	{
				//		++wordIndex;
				//		if ( str[c] == '[' )
				//		{
				//			std::string toCompare = str.substr(str.find('[', c));
				//			Uint32 color = 0;
				//			if ( toCompare == Language::get(4155) )
				//			{
				//				// unknown
				//				color = hudColors.characterSheetLightNeutral;
				//			}
				//			else if ( toCompare == Language::get(4162)
				//				|| toCompare == Language::get(4164) || toCompare == Language::get(4166) )
				//			{
				//				color = makeColor(54, 144, 171, 255);
				//			}
				//			else if ( toCompare == Language::get(4156) )
				//			{
				//				// base pot
				//				color = hudColors.characterSheetGreen;
				//			}
				//			else if ( toCompare == Language::get(4163) )
				//			{
				//				// duplication chance
				//				color = hudColors.characterSheetGreen;
				//			}
				//			else if ( toCompare == Language::get(4157) )
				//			{
				//				// secondary pot
				//				color = hudColors.characterSheetHighlightText;
				//			}
				//			else if ( toCompare == Language::get(4158) )
				//			{
				//				color = hudColors.characterSheetFaintText;
				//			}
				//			else if ( toCompare == Language::get(4160)
				//				|| toCompare == Language::get(4165)
				//				|| toCompare == Language::get(6772)
				//				|| toCompare == Language::get(6768)
				//				|| toCompare == Language::get(6774)
				//				|| toCompare == Language::get(4168) )
				//			{
				//				color = hudColors.characterSheetRed;
				//			}
				//			displayItemName->addWordToHighlight(wordIndex + numLines * Field::TEXT_HIGHLIGHT_WORDS_PER_LINE,
				//				color);
				//			displayItemName->addWordToHighlight((wordIndex + 1) + numLines * Field::TEXT_HIGHLIGHT_WORDS_PER_LINE,
				//				color);
				//			displayItemName->addWordToHighlight((wordIndex + 2) + numLines * Field::TEXT_HIGHLIGHT_WORDS_PER_LINE,
				//				color);
				//			displayItemName->addWordToHighlight((wordIndex + 3) + numLines * Field::TEXT_HIGHLIGHT_WORDS_PER_LINE,
				//				color);
				//		}
				//		prevCharWasWordSeparator = false;
				//		if ( !(c + 1 < str.size() && charIsWordSeparator(str[c + 1])) )
				//		{
				//			continue;
				//		}
				//	}

				//	if ( charIsWordSeparator(str[c]) )
				//	{
				//		prevCharWasWordSeparator = true;
				//	}
				//	else
				//	{
				//		prevCharWasWordSeparator = false;
				//	}
				//}
				itemRequiresTitleReflow = false;
			}
		}

		if ( itemActionType == MAIL_ACTION_OK && strcmp(activateSelectionPrompt->getText(), "") )
		{
			if ( usingGamepad )
			{
				activateSelectionGlyph->path = Input::inputs[playernum].getGlyphPathForBinding("MenuConfirm");
			}
			else
			{
				activateSelectionGlyph->path = Input::inputs[playernum].getGlyphPathForBinding("MenuRightClick");
			}
			if ( auto imgGet = Image::get(activateSelectionGlyph->path.c_str()) )
			{
				activateSelectionGlyph->pos.w = imgGet->getWidth();
				activateSelectionGlyph->pos.h = imgGet->getHeight();
			}

			SDL_Rect pos{ 0, 0, activateSelectionGlyph->pos.w, activateSelectionGlyph->pos.h };
			pos.x += baseFrame->getSize().x + itemDisplayTooltip->getSize().x;
			pos.y += baseFrame->getSize().y + itemDisplayTooltip->getSize().y;
			pos.x += displayItemTextImg->pos.x + displayItemTextImg->pos.w / 2;
			pos.y += displayItemTextImg->pos.y + displayItemTextImg->pos.h;
			pos.y += 4;

			auto activateSelectionPromptPos = SDL_Rect{ pos.x, pos.y + 1, baseFrame->getSize().w, 24 };
			if ( auto textGet = activateSelectionPrompt->getTextObject() )
			{
				activateSelectionPromptPos.x -= textGet->getWidth() / 2;
				activateSelectionPromptPos.x += (8 + pos.w) / 2;
				pos.x = activateSelectionPromptPos.x - 8 - pos.w;
				pos.y += activateSelectionPrompt->getSize().h / 2;
				pos.y -= pos.h / 2;
			}
			activateSelectionPrompt->setSize(activateSelectionPromptPos);
			if ( pos.x % 2 == 1 )
			{
				++pos.x;
			}
			if ( pos.y % 2 == 1 )
			{
				--pos.y;
			}
			activateSelectionGlyph->pos = pos;
			activateSelectionGlyph->disabled = false;
			activateSelectionPrompt->setDisabled(false);
			activateSelectionPrompt->setColor(makeColorRGB(255, 255, 255));
		}
		else if ( itemActionType == MAIL_ACTION_OUTBOX_FULL && strcmp(activateSelectionPrompt->getText(), "") )
		{
			SDL_Rect pos{ 0, 0, activateSelectionGlyph->pos.w, activateSelectionGlyph->pos.h };
			pos.x += baseFrame->getSize().x + itemDisplayTooltip->getSize().x;
			pos.y += baseFrame->getSize().y + itemDisplayTooltip->getSize().y;
			pos.x += displayItemTextImg->pos.x + displayItemTextImg->pos.w / 2;
			pos.y += displayItemTextImg->pos.y + displayItemTextImg->pos.h;
			pos.y += 4;
			pos.x += -4 + 4 * (cos(animInvalidAction * 4 * PI));

			auto activateSelectionPromptPos = SDL_Rect{ pos.x, pos.y + 1, baseFrame->getSize().w, 24 };
			if ( auto textGet = activateSelectionPrompt->getTextObject() )
			{
				activateSelectionPromptPos.x -= textGet->getWidth() / 2;
				//activateSelectionPromptPos.x += (8 + pos.w) / 2;
				pos.x = activateSelectionPromptPos.x - 8 - pos.w;
				pos.y += activateSelectionPrompt->getSize().h / 2;
				pos.y -= pos.h / 2;
			}
			activateSelectionPrompt->setSize(activateSelectionPromptPos);
			if ( pos.y % 2 == 1 )
			{
				--pos.y;
			}
			activateSelectionGlyph->pos = pos;
			activateSelectionGlyph->disabled = true;
			activateSelectionPrompt->setDisabled(false);
			activateSelectionPrompt->setColor(hudColors.characterSheetRed);
		}
	}
	else
	{
		if ( (!usingGamepad && (ticks - animTooltipTicks > TICKS_PER_SECOND / 3))
			|| (usingGamepad)
			|| animTooltip < 0.9999 )
		{
			const real_t fpsScale = getFPSScale(50.0); // ported from 50Hz
			real_t setpointDiffX = fpsScale * std::max(.01, (animTooltip)) / 2.0;
			animTooltip -= setpointDiffX;
			animTooltip = std::max(0.0, animTooltip);
		}
	}

	{
		SDL_Color color;
		getColor(displayItemTextImg->color, &color.r, &color.g, &color.b, &color.a);
		color.a = (Uint8)(192 * animTooltip);
		displayItemTextImg->color = (makeColor(color.r, color.g, color.b, color.a));
	}

	{
		SDL_Color color;
		getColor(displayItemName->getColor(), &color.r, &color.g, &color.b, &color.a);
		color.a = (Uint8)(255 * animTooltip);
		displayItemName->setColor(makeColor(color.r, color.g, color.b, color.a));
	}

	{
		SDL_Color color;
		getColor(activateSelectionPrompt->getColor(), &color.r, &color.g, &color.b, &color.a);
		color.a = (Uint8)(255 * animTooltip);
		activateSelectionPrompt->setColor(makeColor(color.r, color.g, color.b, color.a));
	}

	{
		SDL_Color color;
		getColor(activateSelectionGlyph->color, &color.r, &color.g, &color.b, &color.a);
		color.a = (Uint8)(255 * animTooltip);
		activateSelectionGlyph->color = (makeColor(color.r, color.g, color.b, color.a));
	}

	bool tryClaim = claimCallback;
	bool trySend = sendCallback;
	claimCallback = false;
	sendCallback = false;
	bool activateSelection = false;
	if ( isInteractable )
	{
		if ( !inputs.getUIInteraction(playernum)->selectedItem
			&& !player->GUI.isDropdownActive()
			&& (player->GUI.bModuleAccessibleWithMouse(Player::GUI_t::MODULE_MAILBOX)
				|| player->GUI.bModuleAccessibleWithMouse(Player::GUI_t::MODULE_INVENTORY))
			&& player->bControlEnabled && !gamePaused
			&& !player->usingCommand() )
		{

			if ( Input::inputs[playernum].binaryToggle("MenuCancel") )
			{
				Input::inputs[playernum].consumeBinaryToggle("MenuCancel");
				if ( sendItem1Uid == 0 )
				{
					parentGUI.closeGUI();
					Player::soundCancel();
					return;
				}
				else if ( animRecvItem < 0.001 )
				{
					if ( sendItem1Uid != 0 )
					{
						sendItem1Uid = 0;
						animSendItem1 = 0.0;
						//animPotion1Frame->setDisabled(true);
					}
					Player::soundCancel();
				}
			}
			else
			{
				if ( usingGamepad && Input::inputs[playernum].binaryToggle("MenuConfirm") )
				{
					activateSelection = true;
					Input::inputs[playernum].consumeBinaryToggle("MenuConfirm");
				}
				else if ( !usingGamepad && Input::inputs[playernum].binaryToggle("MenuRightClick") )
				{
					activateSelection = true;
					Input::inputs[playernum].consumeBinaryToggle("MenuRightClick");
				}
			}

			if ( tryClaim )
			{
				activateSelection = true;
			}
		}
	}

	if ( trySend )
	{
		parentGUI.mailboxSendItem();
	}
	else if ( activateSelection && players[playernum] && players[playernum]->entity
		&& animRecvItem < 0.001 )
	{
		if ( itemActionType != MAIL_ACTION_OK && itemActionType != MAIL_ACTION_NONE )
		{
			invalidActionType = INVALID_ACTION_SHAKE_PROMPT;
			animInvalidAction = 1.0;
			animInvalidActionTicks = ticks;
			// play bad feedback sfx
			playSound(90, 64);
		}
		if ( (player->GUI.activeModule == Player::GUI_t::MODULE_MAILBOX || (tryClaim && player->GUI.activeModule == Player::GUI_t::MODULE_INVENTORY))
			&& (itemActionType == MAIL_ACTION_OK || tryClaim )
			)
		{
			if ( (getSelectedMailSlotX() >= MAIL_SLOT_RECV && getSelectedMailSlotX() < 0
				&& getSelectedMailSlotY() == 0) || tryClaim )
			{
				if ( !tryClaim && getSelectedMailSlotX() == MAIL_SLOT_SEND )
				{
					sendItem1Uid = 0;
					animSendItem1 = 0.0;
					animSendItem1Frame->setDisabled(true);
					Player::soundCancel();
				}
				else if ( tryClaim || getSelectedMailSlotX() == MAIL_SLOT_RECV )
				{
					// recv it
					if ( !recvItemFrame->isDisabled()
						&& mailReceiveItem.type != POTION_EMPTY
						&& recvItemUid == 0 )
					{
						recvItemUid = 0;

						Player::soundActivate();
						if ( multiplayer == CLIENT )
						{
							strcpy((char*)net_packet->data, "MBXG");
							net_packet->data[4] = clientnum;
							SDLNet_Write32(mailReceiveItem.appearance, &net_packet->data[5]);
							SDLNet_Write32(parentGUI.mailboxEntityUid, &net_packet->data[9]);
							net_packet->address.host = net_server.host;
							net_packet->address.port = net_server.port;
							net_packet->len = 13;
							sendPacketSafe(net_sock, -1, net_packet, 0);
						}
						else
						{
							parentGUI.mailboxClaimItem();
						}
					}
				}
			}
		}
		else if ( player->GUI.activeModule == Player::GUI_t::MODULE_INVENTORY
			&& itemActionType == MAIL_ACTION_OK )
		{
			if ( auto slotFrame = player->inventoryUI.getInventorySlotFrame(player->inventoryUI.getSelectedSlotX(),
				player->inventoryUI.getSelectedSlotY()) )
			{
				for ( node_t* node = stats[playernum]->inventory.first; node != NULL; node = node->next )
				{
					Item* item = (Item*)node->element;
					if ( !item )
					{
						continue;
					}
					if ( itemCategory(item) == SPELL_CAT )
					{
						continue;
					}

					if ( item->x == player->inventoryUI.getSelectedSlotX()
						&& item->y == player->inventoryUI.getSelectedSlotY()
						&& item->x >= 0 && item->x < player->inventoryUI.getPlayerItemInventoryX()
						&& item->y >= 0 && item->y < player->inventoryUI.getPlayerItemInventoryY() )
					{
						if ( sendItem1Uid == item->uid )
						{
							sendItem1Uid = 0;
							animSendItem1 = 0.0;
							animSendItem1Frame->setDisabled(true);
							Player::soundCancel();
						}
						else
						{
							if ( sendItem1Uid == 0 || true )
							{
								if ( !parentGUI.isItemMailable(item) )
								{
									continue;
								}
								animSendItem1 = 1.0;
								getInventoryItemMailboxAnimSlotPos(slotFrame, player, item->x, item->y, animSendItem1StartX, animSendItem1StartY, mailItemAnimOffsetY);
								sendItem1Uid = item->uid;
								//alchemyResultPotion.type = POTION_EMPTY;
								playSound(139, 64); // click sound
							}
						}
						break;
					}
				}
			}
		}
	}
}

bool GenericGUIMenu::mailboxSendItem()
{
	if ( mailboxGUI.sendItem1Uid != 0 )
	{
		if ( Item* item = uidToItem(mailboxGUI.sendItem1Uid) )
		{
			if ( isItemMailable(item) )
			{
				if ( mailOutboxFull(gui_player) )
				{
					playSound(90, 64);
					messagePlayer(gui_player, MESSAGE_INTERACTION, Language::get(7547));
					return false;
				}
				Player::soundActivate();

				mailboxGUI.sendItem1Uid = 0;

				players[gui_player]->mechanics.mailSent++;

				if ( multiplayer != CLIENT )
				{
					Entity* mailbox = uidToEntity(mailboxEntityUid);
					playSoundEntity(mailbox ? mailbox : players[gui_player]->entity, 939, 128);

					mailboxProcessReward(mailboxEntityUid, item->type, item->beatitude, item->appearance);
				}
				else
				{
					strcpy((char*)net_packet->data, "MBXI");
					net_packet->data[4] = clientnum;
					SDLNet_Write32((Sint32)item->type, &net_packet->data[5]);
					SDLNet_Write16(item->beatitude, &net_packet->data[9]);
					SDLNet_Write32(item->appearance, &net_packet->data[11]);
					SDLNet_Write32(mailboxEntityUid, &net_packet->data[15]);
					net_packet->address.host = net_server.host;
					net_packet->address.port = net_server.port;
					net_packet->len = 19;
					sendPacketSafe(net_sock, -1, net_packet, 0);
				}

				messagePlayer(gui_player, MESSAGE_INTERACTION, Language::get(7546), item->getName());

				consumeItem(item, gui_player);
				return true;
			}
		}
	}
	playSound(90, 64);
	return false;
}

void GenericGUIMenu::mailboxClaimItem()
{
	auto& item = mailboxGUI.mailReceiveItem;
	if ( item.type == POTION_EMPTY || (multiplayer != CLIENT && players[gui_player]->mechanics.mailQueued.size() == 0) )
	{
		return;
	}

	Uint32 appearance = item.appearance;
	Item* claimedItem = newItem(item.type, WORN, 0, 1, item.appearance, true, nullptr);
	Item* pickedUp = itemPickup(gui_player, claimedItem);
	if ( pickedUp )
	{
		mailboxGUI.recvItemUid = pickedUp->uid;
		messagePlayer(gui_player, MESSAGE_MISC, Language::get(504), claimedItem->description());
		playSoundEntityLocal(players[gui_player]->entity, 35 + local_rng.rand() % 3, 32);
	}

	free(claimedItem);
	claimedItem = nullptr;

	mailboxGUI.mailReceiveItem.type = POTION_EMPTY;

	players[gui_player]->mechanics.mailClaimed++;
	if ( multiplayer == CLIENT )
	{
		players[gui_player]->mechanics.mailQueued.clear();

		auto& mailItems = players[gui_player]->mechanics.mailItems;
		for ( auto it = mailItems.begin(); it != mailItems.end(); )
		{
			if ( *it == appearance )
			{
				it = mailItems.erase(it);
			}
			else
			{
				++it;
			}
		}
	}
	else
	{
		auto& mailItems = players[gui_player]->mechanics.mailItems;
		for ( auto it = mailItems.begin(); it != mailItems.end(); )
		{
			if ( *it == players[gui_player]->mechanics.mailQueued.front() )
			{
				it = mailItems.erase(it);
			}
			else
			{
				++it;
			}
		}
		players[gui_player]->mechanics.mailQueued.erase(players[gui_player]->mechanics.mailQueued.begin());
	}

	if ( multiplayer != CLIENT )
	{
		Entity* mailbox = uidToEntity(mailboxEntityUid);
		playSoundEntity(mailbox ? mailbox : players[gui_player]->entity, 940, 128);
	}

	if ( mailboxGUI.recvItemUid != 0 )
	{
		if ( auto item = uidToItem(mailboxGUI.recvItemUid) )
		{
			auto slotType = players[gui_player]->paperDoll.getSlotForItem(*item);
			if ( mailboxGUI.recvItemUid == mailboxGUI.sendItem1Uid )
			{
				mailboxGUI.animRecvItemDestX = mailboxGUI.animSendItem1DestX;
				mailboxGUI.animRecvItemDestY = mailboxGUI.animSendItem1DestY;
				mailboxGUI.animRecvItem = 1.0;
			}
			else if ( slotType != Player::PaperDoll_t::SLOT_MAX ) // on paper doll
			{
				mailboxGUI.animRecvItemDestX = mailboxGUI.animRecvItemStartX;
				mailboxGUI.animRecvItemDestY = mailboxGUI.animRecvItemStartY - players[gui_player]->inventoryUI.getSlotSize();
				mailboxGUI.animRecvItem = 1.0;
			}
			else if ( auto slotFrame = players[gui_player]->inventoryUI.getInventorySlotFrame(item->x, item->y) )
			{
				int mailItemAnimOffsetY = 0; // all animations tested at heightOffsetWhenNotCompact = 200, so needs offset
				if ( !players[gui_player]->bUseCompactGUIHeight() && !players[gui_player]->bUseCompactGUIWidth() )
				{
					mailItemAnimOffsetY = 200 - MailboxGui_t::heightOffsetWhenNotCompact;
				}
				getInventoryItemMailAnimSlotPos(slotFrame, players[gui_player], item->x, item->y,
					mailboxGUI.animRecvItemDestX, mailboxGUI.animRecvItemDestY, mailItemAnimOffsetY);
				mailboxGUI.animRecvItemDestY += 2;
				mailboxGUI.animRecvItemDestY += (players[gui_player]->inventoryUI.bCompactView ? -2 : 0);
				mailboxGUI.animRecvItem = 1.0;
			}
		}
	}
	if ( mailboxGUI.animRecvItem < .999 )
	{
		mailboxGUI.recvItemUid = 0;
	}
}

void GenericGUIMenu::MailboxGui_t::createMailMenu()
{
	const int player = parentGUI.getPlayer();
	if ( !gui || !mailFrame || !players[player]->inventoryUI.frame )
	{
		return;
	}
	if ( mailGUIHasBeenCreated() )
	{
		return;
	}

	SDL_Rect basePos{ 0, 0, mailBaseWidth, 308 };
	mailSlotFrames.clear();

	const int inventorySlotSize = players[player]->inventoryUI.getSlotSize();

	/*{
		auto notificationFrame = alchFrame->addFrame("notification");
		notificationFrame->setHollow(false);
		notificationFrame->setBorder(0);
		notificationFrame->setInheritParentFrameOpacity(false);
		notificationFrame->setDisabled(true);
		notificationFrame->setSize(SDL_Rect{ 0, 0, 180, 56 });

		auto notifBg = notificationFrame->addImage(SDL_Rect{ 0, 0, 180, 56 }, 0xFFFFFFFF,
			"*#images/ui/Alchemy/Alchemy_Notification_00.png", "notif bg");

		auto notifIcon = notificationFrame->addImage(SDL_Rect{ 8, 56 / 2 - players[player]->inventoryUI.getItemSpriteSize() / 2,
			players[player]->inventoryUI.getItemSpriteSize(),
			players[player]->inventoryUI.getItemSpriteSize() }, 0xFFFFFFFF,
			"", "notif icon");

		auto title = notificationFrame->addField("notif title", 128);
		title->setFont("fonts/pixel_maz_multiline.ttf#16#2");
		title->setText("New Title Unlocked!");
		title->setHJustify(Field::justify_t::LEFT);
		title->setVJustify(Field::justify_t::TOP);
		title->setSize(SDL_Rect{ notifIcon->pos.x + notifIcon->pos.w, 8, notificationFrame->getSize().w, 24 });
		title->setColor(makeColor(255, 255, 0, 255));

		auto body = notificationFrame->addField("notif body", 128);
		body->setFont("fonts/pixel_maz_multiline.ttf#16#2");
		body->setText("Blah Blah Blah!");
		body->setHJustify(Field::justify_t::LEFT);
		body->setVJustify(Field::justify_t::TOP);
		body->setSize(SDL_Rect{ notifIcon->pos.x + notifIcon->pos.w, 8 + 18, notificationFrame->getSize().w, 24 });
		body->setColor(makeColor(255, 255, 255, 255));
	}*/

	{
		auto bgFrame = mailFrame->addFrame("mail base");
		bgFrame->setSize(basePos);
		bgFrame->setHollow(false);
		bgFrame->setDisabled(true);
		auto bg = bgFrame->addImage(SDL_Rect{ 0, 0, basePos.w, basePos.h },
			makeColor(255, 255, 255, 255),
			"*#images/ui/Shrines/pillar_box/PillarBox_Base_00.png", "mail base img");

		/*auto alembicItemIcon = bgFrame->addImage(SDL_Rect{ 11, 23, 36, 36 }, 0xFFFFFFFF,
			"", "alchemy item icon");
		alembicItemIcon->disabled = true;

		auto alembicAlchemyBadge = bgFrame->addImage(SDL_Rect{ 8, 6, 190, 60 }, 0xFFFFFFFF,
			"*#images/ui/Alchemy/Alchemy_Badge.png", "alchemy badge");*/

		auto headerFont = "fonts/pixel_maz_multiline.ttf#16#2";
		auto mailTitle = bgFrame->addField("mail title", 128);
		mailTitle->setFont(headerFont);
		mailTitle->setText("");
		mailTitle->setHJustify(Field::justify_t::CENTER);
		mailTitle->setVJustify(Field::justify_t::TOP);
		mailTitle->setSize(SDL_Rect{ 0, 0, 0, 0 });
		mailTitle->setTextColor(hudColors.characterSheetLightNeutral);
		mailTitle->setOutlineColor(makeColor(29, 16, 11, 255));
		/*auto alembicStatus = bgFrame->addField("alchemy alembic status", 128);
		alembicStatus->setFont(headerFont);
		alembicStatus->setText("");
		alembicStatus->setHJustify(Field::justify_t::CENTER);
		alembicStatus->setVJustify(Field::justify_t::TOP);
		alembicStatus->setSize(SDL_Rect{ 0, 0, 0, 0 });
		alembicStatus->setTextColor(hudColors.characterSheetLightNeutral);
		alembicStatus->setOutlineColor(makeColor(29, 16, 11, 255));*/

		auto itemFont = "fonts/pixel_maz_multiline.ttf#16#2";
		{
			auto itemDisplayTooltip = bgFrame->addFrame("mail display tooltip");
			itemDisplayTooltip->setSize(SDL_Rect{ 0, 0, 186, 108 });
			itemDisplayTooltip->setHollow(true);
			itemDisplayTooltip->setInheritParentFrameOpacity(false);
			{
				auto itemNameText = itemDisplayTooltip->addField("item display name", 1024);
				itemNameText->setFont(itemFont);
				itemNameText->setText("");
				itemNameText->setHJustify(Field::justify_t::LEFT);
				itemNameText->setVJustify(Field::justify_t::TOP);
				itemNameText->setSize(SDL_Rect{ 0, 0, 0, 0 });
				itemNameText->setTextColor(hudColors.characterSheetLightNeutral);

				auto itemDisplayTextBg = itemDisplayTooltip->addImage(SDL_Rect{ 0, 0, 186, 42 },
					0xFFFFFFFF, "*#images/ui/Alchemy/Alchemy_LabelName_2Row_00.png", "item text img");
			}
		}

		{
			auto closeBtn = bgFrame->addButton("close mail button");
			SDL_Rect closeBtnPos{ basePos.w - 0 - 36, 32, 26, 26 };
			closeBtn->setSize(closeBtnPos);
			closeBtn->setColor(makeColor(255, 255, 255, 255));
			closeBtn->setHighlightColor(makeColor(255, 255, 255, 255));
			closeBtn->setText("X");
			closeBtn->setFont(itemFont);
			closeBtn->setHideGlyphs(true);
			closeBtn->setHideKeyboardGlyphs(true);
			closeBtn->setHideSelectors(true);
			closeBtn->setMenuConfirmControlType(0);
			closeBtn->setBackground("*#images/ui/Alchemy/Button_X_00.png");
			closeBtn->setBackgroundHighlighted("*#images/ui/Alchemy/Button_XHigh_00.png");
			closeBtn->setBackgroundActivated("*#images/ui/Alchemy/Button_XPress_00.png");
			closeBtn->setTextHighlightColor(makeColor(201, 162, 100, 255));
			closeBtn->setCallback([](Button& button) {
				GenericGUI[button.getOwner()].closeGUI();
				Player::soundCancel();
				});
			closeBtn->setTickCallback(genericgui_deselect_fn);

			auto closeGlyph = bgFrame->addImage(SDL_Rect{ 0, 0, 0, 0 },
				0xFFFFFFFF, "", "close mail glyph");
			closeGlyph->disabled = true;
			closeGlyph->ontop = true;

			auto sendBtn = bgFrame->addButton("send mail button");
			SDL_Rect sendBtnPos{ basePos.w - 120 + 2, 100 + 2, 80, 42 };
			sendBtn->setSize(sendBtnPos);
			sendBtn->setColor(makeColor(255, 255, 255, 255));
			sendBtn->setHighlightColor(makeColor(255, 255, 255, 255));
			sendBtn->setFont(itemFont);
			sendBtn->setText(Language::get(7509));
			sendBtn->setHideGlyphs(true);
			sendBtn->setHideKeyboardGlyphs(true);
			sendBtn->setHideSelectors(true);
			sendBtn->setMenuConfirmControlType(0);
			sendBtn->setBackground("*#images/ui/Shrines/pillar_box/PillarBox_Button_Base_00.png");
			sendBtn->setBackgroundHighlighted("*#images/ui/Shrines/pillar_box/PillarBox_Button_High_00.png");
			sendBtn->setBackgroundActivated("*#images/ui/Shrines/pillar_box/PillarBox_Button_Press_00.png");
			sendBtn->setTextHighlightColor(makeColor(201, 162, 100, 255));
			sendBtn->setCallback([](Button& button) {
				int player = button.getOwner();
				if ( player >= 0 && player < MAXPLAYERS )
				{
					auto& gui = GenericGUI[player].mailboxGUI;
					gui.sendCallback = true;
				}
				});
			sendBtn->setTickCallback(genericgui_deselect_fn);

			auto sendGlyph = bgFrame->addImage(SDL_Rect{ 0, 0, 0, 0 },
				0xFFFFFFFF, "", "send mail glyph");
			sendGlyph->disabled = true;
			sendGlyph->ontop = true;

			auto recvBtn = bgFrame->addButton("recv mail button");
			SDL_Rect recvBtnPos{ basePos.w - 120 + 2, 256 + 2, 80, 42 };
			recvBtn->setSize(recvBtnPos);
			recvBtn->setColor(makeColor(255, 255, 255, 255));
			recvBtn->setHighlightColor(makeColor(255, 255, 255, 255));
			recvBtn->setFont(itemFont);
			recvBtn->setText(Language::get(7510));
			recvBtn->setHideGlyphs(true);
			recvBtn->setHideKeyboardGlyphs(true);
			recvBtn->setHideSelectors(true);
			recvBtn->setMenuConfirmControlType(0);
			recvBtn->setBackground("*#images/ui/Shrines/pillar_box/PillarBox_Button_Base_00.png");
			recvBtn->setBackgroundHighlighted("*#images/ui/Shrines/pillar_box/PillarBox_Button_High_00.png");
			recvBtn->setBackgroundActivated("*#images/ui/Shrines/pillar_box/PillarBox_Button_Press_00.png");
			recvBtn->setTextHighlightColor(makeColor(201, 162, 100, 255));
			recvBtn->setCallback([](Button& button) {
				int player = button.getOwner();
				if ( player >= 0 && player < MAXPLAYERS )
				{
					auto& gui = GenericGUI[player].mailboxGUI;
					gui.claimCallback = true;
				}
				Player::soundActivate();
				});
			recvBtn->setTickCallback(genericgui_deselect_fn);

			auto recvGlyph = bgFrame->addImage(SDL_Rect{ 0, 0, 0, 0 },
				0xFFFFFFFF, "", "recv mail glyph");
			recvGlyph->disabled = true;
			recvGlyph->ontop = true;
		}

		{
			Frame* slotFrame = mailFrame->addFrame("mail send frame");
			SDL_Rect slotPos{ 0, 0, players[player]->inventoryUI.getSlotSize(), players[player]->inventoryUI.getSlotSize() };
			slotFrame->setSize(slotPos);
			slotFrame->setDisabled(true);
			slotFrame->setInheritParentFrameOpacity(false);
			createPlayerInventorySlotFrameElements(slotFrame);
			mailSlotFrames[MAIL_SLOT_SEND + 0 * 100] = slotFrame;

			slotFrame = mailFrame->addFrame("mail recv frame");
			slotFrame->setSize(slotPos);
			slotFrame->setDisabled(true);
			slotFrame->setInheritParentFrameOpacity(false);
			createPlayerInventorySlotFrameElements(slotFrame);
			mailSlotFrames[MAIL_SLOT_RECV + 0 * 100] = slotFrame;
		}
	}

	auto activateSelectionGlyph = mailFrame->addImage(SDL_Rect{ 0, 0, 0, 0 },
		0xFFFFFFFF, "", "activate glyph");
	activateSelectionGlyph->disabled = true;
	activateSelectionGlyph->ontop = true;
	auto activateSelectionPrompt = mailFrame->addField("activate prompt", 64);
	activateSelectionPrompt->setFont("fonts/pixel_maz_multiline.ttf#16#2");
	activateSelectionPrompt->setText("");
	activateSelectionPrompt->setHJustify(Field::justify_t::LEFT);
	activateSelectionPrompt->setVJustify(Field::justify_t::TOP);
	activateSelectionPrompt->setSize(SDL_Rect{ 0, 0, 0, 0 });
	activateSelectionPrompt->setColor(makeColor(255, 255, 255, 255));
	activateSelectionPrompt->setDisabled(true);
	activateSelectionPrompt->setOntop(true);
}

void GenericGUIMenu::MailboxGui_t::selectMailSlot(const int x, const int y)
{
	selectedMailSlotX = x;
	selectedMailSlotY = y;
}

Frame* GenericGUIMenu::MailboxGui_t::getMailSlotFrame(int x, int y) const
{
	if ( mailFrame )
	{
		int key = x + y * 100;
		if ( mailSlotFrames.find(key) != mailSlotFrames.end() )
		{
			return mailSlotFrames.at(key);
		}
	}
	return nullptr;
}

bool GenericGUIMenu::MailboxGui_t::inventoryItemAllowedInGUI(Item* item)
{
	if ( !item ) { return false; }
	if ( item->status == BROKEN )
	{
		return false;
	}

	if ( item->type == SCROLL_MAIL || item->type == SCROLL_COUPON )
	{
		return true;
	}

	return false;
}

void GenericGUIMenu::MailboxGui_t::setItemDisplayNameAndPrice(Item* item, const bool isTooltipForRecvItem)
{
	itemActionType = MAIL_ACTION_NONE;
	if ( !item || item->type == SPELL_ITEM )
	{
		clearItemDisplayed();
	}
	if ( !item )
	{
		return;
	}

	char buf[1024] = "";
	if ( !item->identified )
	{
		if ( isTooltipForRecvItem )
		{
			snprintf(buf, sizeof(buf), "%s (?)", Language::get(4161));
		}
		else
		{
			snprintf(buf, sizeof(buf), "%s %s (?)", ItemTooltips.getItemStatusAdjective(item->type, item->status).c_str(), item->getName());
		}
	}
	else
	{
		snprintf(buf, sizeof(buf), "%s %s (%+d)", ItemTooltips.getItemStatusAdjective(item->type, item->status).c_str(), item->getName(), item->beatitude);
	}

	auto activateSelectionPrompt = mailFrame->findField("activate prompt");
	activateSelectionPrompt->setText("");

	int player = parentGUI.getPlayer();
	if ( isTooltipForRecvItem )
	{
		if ( item->type != POTION_EMPTY )
		{
			itemActionType = MAIL_ACTION_OK;
		}
	}
	else if ( item->type == SCROLL_MAIL || item->type == SCROLL_COUPON )
	{
		bool isEquipped = itemIsEquipped(item, player);
		if ( (!item->identified || isEquipped) && !isTooltipForRecvItem )
		{
			itemActionType = MAIL_ACTION_UNIDENTIFIED;
		}
		else if ( mailOutboxFull(player) )
		{
			itemActionType = MAIL_ACTION_OUTBOX_FULL;
		}
		else
		{
			itemActionType = MAIL_ACTION_OK;
		}
		if ( isEquipped )
		{
			strcat(buf, "\n");
			strcat(buf, Language::get(4165));
		}
		else if ( item->identified )
		{
			/*if ( parentGUI.isItemBaseIngredient(item->type) )
			{
				strcat(buf, "\n");
				strcat(buf, Language::get(4156));
			}
			else if ( parentGUI.isItemSecondaryIngredient(item->type) )
			{
				strcat(buf, "\n");
				strcat(buf, Language::get(4157));
			}
			else
			{
				strcat(buf, "\n");
				strcat(buf, Language::get(4158));
			}*/
		}
		else
		{
			/*if ( !item->identified )
			{
				if ( isTooltipForResultPotion )
				{
					strcat(buf, "\n");
					strcat(buf, Language::get(4162));
				}
				else
				{
					strcat(buf, "\n");
					strcat(buf, Language::get(4160));
				}
			}
			else
			{
				strcat(buf, "\n");
				strcat(buf, Language::get(4155));
			}*/
		}
	}
	else
	{
		itemActionType = MAIL_ACTION_INVALID_ITEM;
	}
	if ( itemDesc != buf )
	{
		itemRequiresTitleReflow = true;
	}
	itemDesc = buf;
	itemType = item->type;
	if ( itemActionType == MAIL_ACTION_OK )
	{
		if ( !isTooltipForRecvItem )
		{
			if ( item->uid == sendItem1Uid )
			{
				activateSelectionPrompt->setText(Language::get(4173));
			}
			else
			{
				activateSelectionPrompt->setText(Language::get(4172));
			}
		}
		else if ( isTooltipForRecvItem )
		{
			bool usingGamepad = inputs.hasController(player) && !inputs.getVirtualMouse(player)->draw_cursor;
			if ( !usingGamepad )
			{
				activateSelectionPrompt->setText(Language::get(6988));
			}
		}
	}
	else if ( !isTooltipForRecvItem && itemActionType == MAIL_ACTION_OUTBOX_FULL )
	{
		if ( sendItem1Uid == 0 )
		{
			activateSelectionPrompt->setText(Language::get(7548));
		}
	}
}

bool GenericGUIMenu::MailboxGui_t::warpMouseToSelectedMailItem(Item* snapToItem, Uint32 flags)
{
	if ( mailGUIHasBeenCreated() )
	{
		int x = getSelectedMailSlotX();
		int y = getSelectedMailSlotY();
		if ( snapToItem )
		{
			x = snapToItem->x;
			y = snapToItem->y;
		}

		if ( auto slot = getMailSlotFrame(x, y) )
		{
			int playernum = parentGUI.getPlayer();
			auto player = players[playernum];
			if ( !isInteractable )
			{
				//messagePlayer(0, "[Debug]: select item queued");
				player->inventoryUI.cursor.queuedModule = Player::GUI_t::MODULE_MAILBOX;
				player->inventoryUI.cursor.queuedFrameToWarpTo = slot;
				return false;
			}
			else
			{
				//messagePlayer(0, "[Debug]: select item warped");
				player->inventoryUI.cursor.queuedModule = Player::GUI_t::MODULE_NONE;
				player->inventoryUI.cursor.queuedFrameToWarpTo = nullptr;
				slot->warpMouseToFrame(playernum, flags);
			}
			return true;
		}
	}
	return false;
}

void GenericGUIMenu::MailboxGui_t::clearItemDisplayed()
{
	itemType = -1;
	itemActionType = MAIL_ACTION_NONE;
}

bool GenericGUIMenu::isItemMailable(const Item* item)
{
	if ( !item )
	{
		return false;
	}

	if ( !mailboxGUI.inventoryItemAllowedInGUI(const_cast<Item*>(item)) )
	{
		return false;
	}

	if ( itemIsEquipped(item, gui_player) )
	{
		return false; // don't want to deal with client/server desync problems here.
	}

	return true;
}