#pragma once

#include "Engine/GameInstance.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Client/MMOCommunityTypes.h"
#include "MMO/Client/MMOEconomyTypes.h"
#include "MMO/Client/MMOSocialTypes.h"
#include "MMO/Runtime/MMOClientBusinessSubsystem.h"
#include "MMO/Runtime/MMOClientBusinessTypes.h"
#include "MMO/Runtime/MMOClientCommandSubsystem.h"

namespace MMOClientTestCommandAdapter
{
	inline bool RegisterAll(UGameInstance* GameInstance, FString& OutError)
	{
		UMMOClientCommandSubsystem* Commands = GameInstance
			? GameInstance->GetSubsystem<UMMOClientCommandSubsystem>() : nullptr;
		if (!Commands)
		{
			OutError = TEXT("test_command_subsystem_missing");
			return false;
		}
		UMMOClientBusinessSubsystem* Runtime =
			GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>();
		if (!Runtime
			|| !Runtime->SetRuntimeMode(EMMOClientRuntimeMode::Standalone, OutError)
			|| !Runtime->NotifyAuthenticationStarted(OutError)
			|| !Runtime->NotifyAccountAuthenticated(1001, OutError)
			|| !Runtime->BeginWorldEntry(2001, 1, OutError)
			|| !Runtime->NotifyWorldReady(3001, OutError))
		{
			if (OutError.IsEmpty()) OutError = TEXT("test_business_runtime_setup_failed");
			return false;
		}
		const FMMOClientCommandHandler Handler =
			FMMOClientCommandHandler::CreateLambda(
				[](const FMMOClientCommandEnvelope&, FMMOClientError&)
				{
					return EMMOClientCommandDispatchResult::AwaitingServer;
				});
		const auto Register = [&](FName FeatureId, FName CommandType,
			const UScriptStruct* PayloadType)
		{
			return Commands->RegisterCommandHandler(
				FeatureId, CommandType, PayloadType, GameInstance,
				Handler, OutError);
		};

		return Register(FMMOClientFeatureIds::World,
				FMMOClientCommandNames::InteractNpc,
				FMMOClientNpcInteractionIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::World,
				FMMOClientCommandNames::OpenLoot,
				FMMOClientOpenLootIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::World,
				FMMOClientCommandNames::ClaimLoot,
				FMMOClientClaimLootIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::World,
				FMMOClientCommandNames::OpenShop,
				FMMOClientOpenShopIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Economy,
				FMMOClientCommandNames::BuyShopOffer,
				FMMOClientBuyShopOfferIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Economy,
				FMMOClientCommandNames::SellItem,
				FMMOClientSellItemIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Gameplay,
				FMMOClientCommandNames::MutateQuest,
				FMMOClientQuestMutationIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Social,
				FMMOClientCommandNames::PartyAction,
				FMMOClientPartyActionIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Social,
				FMMOClientCommandNames::FriendAction,
				FMMOClientFriendActionIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Community,
				FMMOClientCommandNames::ChatAction,
				FMMOClientChatIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Community,
				FMMOClientCommandNames::GuildAction,
				FMMOClientGuildActionIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Economy,
				FMMOClientCommandNames::TradeAction,
				FMMOClientTradeIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Economy,
				FMMOClientCommandNames::MailAction,
				FMMOClientMailIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Economy,
				FMMOClientCommandNames::AuctionAction,
				FMMOClientAuctionIntent::StaticStruct());
	}
}
