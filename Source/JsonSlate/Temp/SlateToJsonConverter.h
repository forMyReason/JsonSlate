#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Internationalization/Text.h"
#include "Misc/StringBuilder.h"
#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Runtime/Core/Public/Modules/ModuleInterface.h"

class FSlateToJsonConverter
{
public:
    // 主转换函数
    static TSharedPtr<FJsonObject> ConvertSlateCodeToJson(const FString& SlateCode);

private:
    // 解析 Slate 代码并构建 JSON
    static TSharedPtr<FJsonObject> ParseSlateExpression(const FString& Expression, int32& Pos);
    
    // 解析控件名称
    static FString ParseWidgetName(const FString& Expression, int32& Pos);
    
    // 解析属性
    static void ParseProperties(const FString& Expression, int32& Pos, const TSharedPtr<FJsonObject>& JsonObject);
    
    // 解析属性值
    static TSharedPtr<FJsonValue> ParsePropertyValue(const FString& Expression, int32& Pos);
    
    // 解析 LOCTEXT 宏
    static FString ParseLoctext(const FString& Expression, int32& Pos);
    
    // 跳过空白字符
    static void SkipWhitespace(const FString& Expression, int32& Pos);
    
    // 查找匹配的括号
    static int32 FindMatchingParenthesis(const FString& Expression, int32 StartPos);
};