#include "JsonToSlateConverterString.h"

FString FJsonToSlateConverterString::ConvertJsonToSlateCode(const TSharedPtr<FJsonObject>& JsonObject)
{
    return ProcessJsonObject(JsonObject);
}

FString FJsonToSlateConverterString::ProcessJsonObject(const TSharedPtr<FJsonObject>& JsonObject, int32 IndentLevel)
{
    FString Result;
    
    // 获取控件类型
    FString WidgetType;
    if (JsonObject->TryGetStringField(TEXT("WidgetType"), WidgetType))
    {
        // 检查是否有 Aka (SAssignNew)
        FString Aka;
        if (JsonObject->TryGetStringField(TEXT("Aka"), Aka))
        {
            Result += FString::Printf(TEXT("SAssignNew(%s, %s)"), *Aka, *WidgetType);
        }
        else
        {
            Result += FString::Printf(TEXT("SNew(%s)"), *WidgetType);
        }
    }
    else
    {
        // 如果没有 WidgetType，则默认为 SBox 或其他容器
        Result += TEXT("SNew(SBox)");
    }
    
    // 处理属性
    FString Properties = ProcessProperties(JsonObject, IndentLevel);
    if (!Properties.IsEmpty())
    {
        Result += TEXT("\n") + Properties;
    }
    
    // 处理内容 (子组件)
    const TSharedPtr<FJsonObject>* ContentObject;
    if (JsonObject->TryGetObjectField(TEXT("Content"), ContentObject))
    {
        FString Content = ProcessJsonObject(*ContentObject, IndentLevel + 1);
        Result += FString::Printf(TEXT("\n%s[\n%s\n%s]"), 
            *GenerateIndent(IndentLevel), 
            *Content, 
            *GenerateIndent(IndentLevel));
    }
    
    return Result;
}

FString FJsonToSlateConverterString::ProcessProperties(const TSharedPtr<FJsonObject>& JsonObject, int32 IndentLevel)
{
    FString Result;
    
    for (auto& Field : JsonObject->Values)
    {
        FString FieldName = Field.Key;
        
        // 跳过特殊字段
        if (FieldName == TEXT("WidgetType") || FieldName == TEXT("Aka") || FieldName == TEXT("Content"))
        {
            continue;
        }
        
        FString PropertyValue = ProcessPropertyValue(Field.Value);
        Result += FString::Printf(TEXT("\n%s.%s(%s)"), 
            *GenerateIndent(IndentLevel), 
            *FieldName, 
            *PropertyValue);
    }
    
    return Result;
}

FString FJsonToSlateConverterString::ProcessPropertyValue(const TSharedPtr<FJsonValue>& JsonValue)
{
    switch (JsonValue->Type)
    {
    case EJson::String:
        {
            FString StringValue;
            JsonValue->TryGetString(StringValue);
            
            // 检查是否是应该使用 LOCTEXT 的文本属性
            // 这里可以根据需要添加更多启发式规则
            if (StringValue.Len() > 0 && !StringValue.IsNumeric())
            {
                // 创建一个简单的键名
                FString Key = StringValue;
                Key.ReplaceInline(TEXT(" "), TEXT("_"));
                Key.ReplaceInline(TEXT("."), TEXT("_"));
                Key.ReplaceInline(TEXT(","), TEXT("_"));
                
                return FString::Printf(TEXT("LOCTEXT(\"%s\", \"%s\")"), *Key, *StringValue);
            }
            
            return FString::Printf(TEXT("\"%s\""), *StringValue);
        }
        
    case EJson::Number:
        {
            double NumberValue;
            JsonValue->TryGetNumber(NumberValue);
            
            // 检查是否是浮点数
            if (FMath::Abs(NumberValue - FMath::FloorToDouble(NumberValue)) > 0.0)
            {
                return FString::Printf(TEXT("%.2ff"), NumberValue);
            }
            
            return FString::Printf(TEXT("%d"), FMath::RoundToInt(NumberValue));
        }
        
    case EJson::Boolean:
        {
            bool BoolValue;
            JsonValue->TryGetBool(BoolValue);
            return BoolValue ? TEXT("true") : TEXT("false");
        }
        
    case EJson::Array:
        {
            // 处理数组类型属性
            const TArray<TSharedPtr<FJsonValue>>* ArrayValue;
            JsonValue->TryGetArray(ArrayValue);
            
            FString ArrayResult = TEXT("TArray<FString>{");
            for (int32 i = 0; i < ArrayValue->Num(); i++)
            {
                ArrayResult += ProcessPropertyValue((*ArrayValue)[i]);
                if (i < ArrayValue->Num() - 1)
                {
                    ArrayResult += TEXT(", ");
                }
            }
            ArrayResult += TEXT("}");
            
            return ArrayResult;
        }
        
    default:
        return TEXT("");
    }
}

FString FJsonToSlateConverterString::GenerateIndent(int32 IndentLevel)
{
    FString Indent;
    for (int32 i = 0; i < IndentLevel; i++)
    {
        Indent += TEXT("    "); // 4个空格作为缩进
    }
    return Indent;
}