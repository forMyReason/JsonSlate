// Copyright Epic Games, Inc. All Rights Reserved.

#include "JsonSlateCommands.h"

#define LOCTEXT_NAMESPACE "FJsonSlateModule"

void FJsonSlateCommands::RegisterCommands()
{
	UI_COMMAND(JsonSlatePluginAction, "JsonSlate", "Execute JsonSlate action", EUserInterfaceActionType::Button, FInputChord());
}

#undef LOCTEXT_NAMESPACE
