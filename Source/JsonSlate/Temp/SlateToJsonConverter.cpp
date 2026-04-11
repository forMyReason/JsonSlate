#include "SlateToJsonConverter.h"
#include "Internationalization/Text.h"

// Slate To Json
// #include "SlateToJsonConverter.h"
// void ExecuteSlate()
// {
// 	FString SlateCode = TEXT(R"(
// 		    SNew(SCheckBox)
// 		    .Padding(2.5f)
// 		    [
// 		        SNew(STextBlock)
// 				.Text(LOCTEXT("Key", "Key"))
// 		    ]
// 		)"
// 	);
//
// 	TSharedPtr<FJsonObject> JsonResult = FSlateToJsonConverter::ConvertSlateCodeToJson(SlateCode);
//
// 	// 将 JSON 对象转换为字符串
// 	FString OutputString;
// 	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
// 	FJsonSerializer::Serialize(JsonResult.ToSharedRef(), Writer);
// 	UE_LOG(LogTemp, Display, TEXT("Converted JSON: %s"), *OutputString);
// }

TSharedPtr<FJsonObject> FSlateToJsonConverter::ConvertSlateCodeToJson(const FString& SlateCode)
{
    int32 Pos = 0;
    return ParseSlateExpression(SlateCode, Pos);
}

void FSlateToJsonConverter::SkipWhitespace(const FString& Expression, int32& Pos)
{
    while (Pos < Expression.Len() && FChar::IsWhitespace(Expression[Pos]))
    {
        Pos++;
    }
}

FString FSlateToJsonConverter::ParseWidgetName(const FString& Expression, int32& Pos)
{
    SkipWhitespace(Expression, Pos);
    FString WidgetName;
    while (Pos < Expression.Len() && Expression[Pos] != ')')
    {
        WidgetName += Expression[Pos++];
    }
    
    if (Expression[Pos] == ')') Pos++;
    
    return WidgetName.TrimStartAndEnd();
}

TSharedPtr<FJsonObject> FSlateToJsonConverter::ParseSlateExpression(const FString& Expression, int32& Pos)
{
    SkipWhitespace(Expression, Pos);
    
    TSharedPtr<FJsonObject> ResultJson = MakeShared<FJsonObject>();
    
    // 检查是 SNew 还是 SAssignNew
    if (Expression.Mid(Pos, 5) == TEXT("SNew("))
    {
        Pos += 5; // 跳过 "SNew("
        FString WidgetName = ParseWidgetName(Expression, Pos);
        ResultJson->SetStringField(TEXT("WidgetType"), WidgetName);
    }
    
    else if (Expression.Mid(Pos, 12) == TEXT("SAssignNew("))
    {
        Pos += 12; // 跳过 "SAssignNew("
        
        // 解析变量名
        FString VariableName;
        while (Pos < Expression.Len() && Expression[Pos] != ',' && Expression[Pos] != ')')
        {
            VariableName += Expression[Pos++];
        }
        
        if (Expression[Pos] == ',') Pos++;
        SkipWhitespace(Expression, Pos);
        
        // 解析控件名
        FString WidgetName = ParseWidgetName(Expression, Pos);
        ResultJson->SetStringField(TEXT("WidgetType"), WidgetName);
        ResultJson->SetStringField(TEXT("Aka"), VariableName);
    }
    
    // 解析属性
    ParseProperties(Expression, Pos, ResultJson);
    
    return ResultJson;
}

void FSlateToJsonConverter::ParseProperties(const FString& Expression, int32& Pos, const TSharedPtr<FJsonObject>& JsonObject)
{
    SkipWhitespace(Expression, Pos);
    
    while (Pos < Expression.Len())
    {
        // 检查是否开始子组件
        if (Expression[Pos] == '[')
        {
            Pos++; // 跳过 '['
            SkipWhitespace(Expression, Pos);
            
            // 解析子组件
            TSharedPtr<FJsonObject> ContentJson = ParseSlateExpression(Expression, Pos);
            JsonObject->SetObjectField(TEXT("Content"), ContentJson);
            
            SkipWhitespace(Expression, Pos);
            if (Expression[Pos] == ']') Pos++; // 跳过 ']'
            
            continue;
        }
        
        // 检查是否属性开始
        if (Expression[Pos] == '.')
        {
            Pos++; // 跳过 '.'
            
            // 解析属性名
            FString PropertyName;
            while (Pos < Expression.Len() && FChar::IsAlnum(Expression[Pos]) || Expression[Pos] == '_')
            {
                PropertyName += Expression[Pos++];
            }
            
            SkipWhitespace(Expression, Pos);
            
            // 检查是否有括号
            if (Expression[Pos] == '(')
            {
                Pos++; // 跳过 '('
                SkipWhitespace(Expression, Pos);
                
                // 解析属性值
                TSharedPtr<FJsonValue> PropertyValue = ParsePropertyValue(Expression, Pos);
                
                SkipWhitespace(Expression, Pos);
                if (Expression[Pos] == ')') Pos++; // 跳过 ')'
                
                JsonObject->SetField(PropertyName, PropertyValue);
            }
        }
        else
        {
            // 没有更多属性了
            break;
        }
        
        SkipWhitespace(Expression, Pos);
    }
}

TSharedPtr<FJsonValue> FSlateToJsonConverter::ParsePropertyValue(const FString& Expression, int32& Pos)
{
    SkipWhitespace(Expression, Pos);
    
    if (Pos >= Expression.Len())
        return MakeShared<FJsonValueString>(TEXT(""));
    
    // 检查是否是 LOCTEXT 宏
    if (Expression.Mid(Pos, 8) == TEXT("LOCTEXT("))
    {
        Pos += 8; // 跳过 "LOCTEXT("
        FString TextValue = ParseLoctext(Expression, Pos);
        return MakeShared<FJsonValueString>(TextValue);
    }
    // 检查是否是数字
    else if (FChar::IsDigit(Expression[Pos]) || Expression[Pos] == '-' || Expression[Pos] == '.')
    {
        FString NumberStr;
        while (Pos < Expression.Len() && (FChar::IsDigit(Expression[Pos]) || Expression[Pos] == '.' || Expression[Pos] == 'f' || Expression[Pos] == '-'))
        {
            if (Expression[Pos] != 'f') // 跳过浮点数后缀
                NumberStr += Expression[Pos];
            Pos++;
        }
        
        // 尝试转换为数字
        if (NumberStr.Contains(TEXT(".")))
        {
            double DoubleValue = FCString::Atod(*NumberStr);
            return MakeShared<FJsonValueNumber>(DoubleValue);
        }
        else
        {
            int32 IntValue = FCString::Atoi(*NumberStr);
            return MakeShared<FJsonValueNumber>(IntValue);
        }
    }
    // 默认为字符串
    else
    {
        FString StringValue;
        while (Pos < Expression.Len() && Expression[Pos] != ')' && Expression[Pos] != ',')
        {
            StringValue += Expression[Pos++];
        }
        
        return MakeShared<FJsonValueString>(StringValue.TrimStartAndEnd());
    }
}

FString FSlateToJsonConverter::ParseLoctext(const FString& Expression, int32& Pos)
{
    SkipWhitespace(Expression, Pos);
    
    // 跳过第一个参数（命名空间）
    if (Expression[Pos] == '"')
    {
        Pos++; // 跳过开头的引号
        while (Pos < Expression.Len() && Expression[Pos] != '"')
        {
            Pos++;
        }
        if (Expression[Pos] == '"') Pos++;
    }
    
    SkipWhitespace(Expression, Pos);
    if (Expression[Pos] == ',') Pos++;
    SkipWhitespace(Expression, Pos);
    
    // 提取第二个参数（实际文本）
    FString TextValue;
    if (Expression[Pos] == '"')
    {
        Pos++; // 跳过开头的引号
        while (Pos < Expression.Len() && Expression[Pos] != '"')
        {
            TextValue += Expression[Pos++];
        }
        if (Expression[Pos] == '"') Pos++;
    }
    
    SkipWhitespace(Expression, Pos);
    if (Expression[Pos] == ')') Pos++;
    
    return TextValue;
}

int32 FSlateToJsonConverter::FindMatchingParenthesis(const FString& Expression, int32 StartPos)
{
    int32 Depth = 1;
    int32 Pos = StartPos;
    
    while (Pos < Expression.Len() && Depth > 0)
    {
        if (Expression[Pos] == '(')
        {
            Depth++;
        }
        else if (Expression[Pos] == ')')
        {
            Depth--;
        }
        Pos++;
    }
    
    return Pos - 1;
}