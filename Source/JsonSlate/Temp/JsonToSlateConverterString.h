#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Internationalization/Text.h"
#include "Misc/StringBuilder.h"

class FJsonToSlateConverterString
{
public:
	// 主转换函数
	static FString ConvertJsonToSlateCode(const TSharedPtr<FJsonObject>& JsonObject);

private:
	// 递归处理 JSON 对象
	static FString ProcessJsonObject(const TSharedPtr<FJsonObject>& JsonObject, int32 IndentLevel = 0);
    
	// 处理属性
	static FString ProcessProperties(const TSharedPtr<FJsonObject>& JsonObject, int32 IndentLevel);
    
	// 处理属性值
	static FString ProcessPropertyValue(const TSharedPtr<FJsonValue>& JsonValue);
    
	// 生成缩进
	static FString GenerateIndent(int32 IndentLevel);
};
