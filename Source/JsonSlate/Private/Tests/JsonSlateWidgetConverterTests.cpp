#include "JsonToSlateWidgetConverter.h"

#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FJsonSlateSupportedWidgetsTest,
	"JsonSlate.Converter.SupportedWidgets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FJsonSlateSupportedWidgetsTest::RunTest(const FString& Parameters)
{
	const TCHAR* WidgetTypes[] = {
		TEXT("SCheckBox"),
		TEXT("STextBlock"),
		TEXT("SButton"),
		TEXT("SEditableTextBox"),
		TEXT("SComboBox"),
		TEXT("SSeparator"),
		TEXT("SBorder"),
		TEXT("SBox"),
		TEXT("SHorizontalBox"),
		TEXT("SVerticalBox"),
		TEXT("SScrollBox"),
		TEXT("SListView")
	};

	for (const TCHAR* WidgetType : WidgetTypes)
	{
		const TSharedPtr<FJsonObject> Body = MakeShared<FJsonObject>();
		if (FCString::Stricmp(WidgetType, TEXT("SHorizontalBox")) == 0
			|| FCString::Stricmp(WidgetType, TEXT("SVerticalBox")) == 0)
		{
			Body->SetArrayField(TEXT("Slots"), TArray<TSharedPtr<FJsonValue>>());
		}
		else if (FCString::Stricmp(WidgetType, TEXT("SListView")) == 0)
		{
			Body->SetArrayField(TEXT("Items"), TArray<TSharedPtr<FJsonValue>>());
		}

		const TSharedPtr<FJsonObject> Node = MakeShared<FJsonObject>();
		Node->SetObjectField(WidgetType, Body);
		const TSharedRef<SWidget> Widget = FJsonToSlateWidgetConverter::CreateWidgetFromJson(Node);
		TestEqual(FString::Printf(TEXT("Create %s"), WidgetType), Widget->GetType(), FName(WidgetType));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FJsonSlateNestedLayoutTest,
	"JsonSlate.Converter.NestedLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FJsonSlateNestedLayoutTest::RunTest(const FString& Parameters)
{
	const FString JsonText = TEXT(
		"{\"SVerticalBox\":{\"Slots\":["
		"{\"STextBlock\":{\"Text\":\"Title\"},\"AutoHeight\":true},"
		"{\"SButton\":{\"Text\":\"Run\"},\"Padding\":4}"
		"]}}");
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	TSharedPtr<FJsonObject> Node;
	if (!TestTrue(TEXT("Nested JSON deserializes"), FJsonSerializer::Deserialize(Reader, Node)) || !Node.IsValid())
	{
		return false;
	}

	const TSharedRef<SWidget> Widget = FJsonToSlateWidgetConverter::CreateWidgetFromJson(Node);
	TestEqual(TEXT("Create vertical layout"), Widget->GetType(), FName(TEXT("SVerticalBox")));
	TestEqual(TEXT("Create both slots"), Widget->GetChildren()->Num(), 2);
	TestEqual(TEXT("First slot is text"), Widget->GetChildren()->GetChildAt(0)->GetType(), FName(TEXT("STextBlock")));
	TestEqual(TEXT("Second slot is button"), Widget->GetChildren()->GetChildAt(1)->GetType(), FName(TEXT("SButton")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FJsonSlateInvalidNodesTest,
	"JsonSlate.Converter.InvalidNodes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FJsonSlateInvalidNodesTest::RunTest(const FString& Parameters)
{
	TArray<TSharedPtr<FJsonObject>> InvalidNodes;
	InvalidNodes.Add(MakeShared<FJsonObject>());

	const TSharedPtr<FJsonObject> MultipleWidgets = MakeShared<FJsonObject>();
	MultipleWidgets->SetObjectField(TEXT("STextBlock"), MakeShared<FJsonObject>());
	MultipleWidgets->SetObjectField(TEXT("SButton"), MakeShared<FJsonObject>());
	InvalidNodes.Add(MultipleWidgets);

	const TSharedPtr<FJsonObject> UnknownField = MakeShared<FJsonObject>();
	const TSharedPtr<FJsonObject> TextBody = MakeShared<FJsonObject>();
	TextBody->SetStringField(TEXT("Text"), TEXT("Valid"));
	TextBody->SetStringField(TEXT("Texts"), TEXT("Invalid"));
	UnknownField->SetObjectField(TEXT("STextBlock"), TextBody);
	InvalidNodes.Add(UnknownField);

	for (const TSharedPtr<FJsonObject>& Node : InvalidNodes)
	{
		const TSharedRef<SWidget> Widget = FJsonToSlateWidgetConverter::CreateWidgetFromJson(Node);
		TestEqual(TEXT("Invalid nodes return the error panel"), Widget->GetType(), FName(TEXT("SBorder")));
	}
	return true;
}

#endif
