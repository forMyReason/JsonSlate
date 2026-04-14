#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

TSharedRef<SWidget> MakeJsonSlateJsonErrorPanel(const FString& ErrorTypeTitle, const FString& DetailBody, const FString& FilePathForHint = FString());
