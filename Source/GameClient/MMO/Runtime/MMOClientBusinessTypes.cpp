#include "MMO/Runtime/MMOClientBusinessTypes.h"

const FName FMMOClientFeatureIds::Character(TEXT("Character"));
const FName FMMOClientFeatureIds::Inventory(TEXT("Inventory"));
const FName FMMOClientFeatureIds::Gameplay(TEXT("Gameplay"));
const FName FMMOClientFeatureIds::Combat(TEXT("Combat"));
const FName FMMOClientFeatureIds::World(TEXT("World"));
const FName FMMOClientFeatureIds::Movement(TEXT("Movement"));
const FName FMMOClientFeatureIds::Social(TEXT("Social"));
const FName FMMOClientFeatureIds::Community(TEXT("Community"));
const FName FMMOClientFeatureIds::Economy(TEXT("Economy"));
const FName FMMOClientFeatureIds::Targeting(TEXT("Targeting"));

const FName FMMOClientCommandNames::InteractNpc(TEXT("World.InteractNpc"));
const FName FMMOClientCommandNames::OpenLoot(TEXT("World.OpenLoot"));
const FName FMMOClientCommandNames::ClaimLoot(TEXT("World.ClaimLoot"));
const FName FMMOClientCommandNames::OpenShop(TEXT("World.OpenShop"));
const FName FMMOClientCommandNames::BuyShopOffer(TEXT("Shop.BuyOffer"));
const FName FMMOClientCommandNames::SellItem(TEXT("Shop.SellItem"));
const FName FMMOClientCommandNames::MutateQuest(TEXT("Quest.Mutate"));
const FName FMMOClientCommandNames::PartyAction(TEXT("Social.PartyAction"));
const FName FMMOClientCommandNames::FriendAction(TEXT("Social.FriendAction"));
const FName FMMOClientCommandNames::ChatAction(TEXT("Community.ChatAction"));
const FName FMMOClientCommandNames::GuildAction(TEXT("Community.GuildAction"));
const FName FMMOClientCommandNames::TradeAction(TEXT("Economy.TradeAction"));
const FName FMMOClientCommandNames::MailAction(TEXT("Economy.MailAction"));
const FName FMMOClientCommandNames::AuctionAction(TEXT("Economy.AuctionAction"));
