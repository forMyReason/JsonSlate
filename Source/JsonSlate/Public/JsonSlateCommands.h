// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/Commands.h"
#include "JsonSlateStyle.h"

class FJsonSlateCommands : public TCommands<FJsonSlateCommands>
{
public:

	FJsonSlateCommands()
		: TCommands<FJsonSlateCommands>(TEXT("JsonSlate"), NSLOCTEXT("Contexts", "JsonSlate", "JsonSlate Plugin"), NAME_None, FJsonSlateStyle::GetStyleSetName())
	{
	}

	// TCommands<> interface
	virtual void RegisterCommands() override;

public:
	TSharedPtr< FUICommandInfo > JsonSlatePluginAction;
};
