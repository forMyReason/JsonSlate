# 在输出日志中打印（Unreal Python）
try:
    import unreal
    unreal.log("[JsonSlate] editor_log_hello.py: unreal.log 调用成功")
except Exception as e:
    print(f"[JsonSlate] editor_log_hello.py: unreal 不可用 ({e})")
