# JsonSlate：在 Slate Tick 上摊销耗时逻辑，避免单次 ExecPythonCommand 长时间卡死编辑器。

from __future__ import annotations

import unreal

_ACTIVE_RUNNERS: list = []


def install_scripts_path():
    """OnClick 以源码 exec 运行时无 __file__，需把 PythonScripts 加入 sys.path。"""
    import os
    import sys

    marker = "JsonSlate/PythonScripts"
    for entry in sys.path:
        if marker in entry.replace("\\", "/"):
            return

    try:
        plugins = unreal.PluginManager.get_discovered_plugins()
    except Exception as exc:
        unreal.log_error(f"jsonslate_deferred: PluginManager 不可用 ({exc})")
        return

    for plugin in plugins:
        if plugin.get_name() and plugin.get_name().lower() == "jsonslate":
            scripts_dir = os.path.normpath(
                os.path.join(plugin.get_base_dir(), "Source", "JsonSlate", "PythonScripts")
            )
            if scripts_dir not in sys.path:
                sys.path.insert(0, scripts_dir)
            return

    try:
        scripts_dir = os.path.normpath(
            os.path.join(
                unreal.Paths.project_plugins_dir(),
                "JsonSlate",
                "Source",
                "JsonSlate",
                "PythonScripts",
            )
        )
        if os.path.isdir(scripts_dir) and scripts_dir not in sys.path:
            sys.path.insert(0, scripts_dir)
            return
    except Exception:
        pass

    unreal.log_error("jsonslate_deferred: 未找到 JsonSlate 插件路径")


def _unregister_tick(handle_ref):
    handle = handle_ref[0]
    if handle is None:
        return
    handle_ref[0] = None
    try:
        unreal.unregister_slate_pre_tick_callback(handle)
    except Exception:
        try:
            unreal.unregister_slate_post_tick_callback(handle)
        except Exception:
            pass


def _register_tick(tick_fn):
    handle_ref = [None]

    def wrapper(delta_time=0.0):
        tick_fn(delta_time)

    try:
        handle_ref[0] = unreal.register_slate_pre_tick_callback(wrapper)
    except Exception:
        handle_ref[0] = unreal.register_slate_post_tick_callback(wrapper)
    return handle_ref


def _release_runner(runner):
    try:
        _ACTIVE_RUNNERS.remove(runner)
    except ValueError:
        pass


def run_after_elapsed(seconds, on_complete, *, label="", progress_interval=1.0):
    """用 delta_time 跨帧累计等待，不用 time.sleep。"""
    seconds = float(seconds)
    if seconds <= 0:
        on_complete()
        return None

    elapsed = [0.0]
    next_log_at = [0.0]
    done = [False]
    runner = {}

    def _tick(delta_time=0.0):
        if done[0]:
            return
        elapsed[0] += float(delta_time) if delta_time else 0.0

        if label and progress_interval > 0 and elapsed[0] >= next_log_at[0]:
            remaining = max(0.0, seconds - elapsed[0])
            unreal.log(f"{label}: 分帧等待中… 剩余约 {remaining:.1f}s")
            next_log_at[0] += float(progress_interval)

        if elapsed[0] < seconds:
            return

        done[0] = True
        _unregister_tick(runner["handle"])
        _release_runner(runner)
        if label:
            unreal.log(f"{label}: 分帧等待结束")
        try:
            on_complete()
        except Exception as exc:
            unreal.log_error(f"{label}: on_complete 失败: {exc}")

    if label:
        unreal.log_warning(
            f"{label}: 开始分帧等待约 {seconds}s（Slate Tick，编辑器应保持可交互）"
        )

    runner["handle"] = _register_tick(_tick)
    _ACTIVE_RUNNERS.append(runner)
    return runner


def run_batched(items, process_one, on_complete, *, items_per_tick=32, label=""):
    """每帧最多处理 items_per_tick 个元素。"""
    if items_per_tick <= 0:
        items_per_tick = 32

    item_list = list(items)
    if not item_list:
        on_complete([])
        return None

    index = [0]
    results = []
    done = [False]
    runner = {}

    def _tick(delta_time=0.0):
        if done[0]:
            return
        budget = items_per_tick
        while budget > 0 and index[0] < len(item_list):
            results.append(process_one(item_list[index[0]]))
            index[0] += 1
            budget -= 1

        if index[0] < len(item_list):
            return

        done[0] = True
        _unregister_tick(runner["handle"])
        _release_runner(runner)
        try:
            on_complete(results)
        except Exception as exc:
            unreal.log_error(f"{label}: on_complete 失败: {exc}")

    if label:
        unreal.log(f"{label}: 分帧处理 {len(item_list)} 项，每帧最多 {items_per_tick} 个")

    runner["handle"] = _register_tick(_tick)
    _ACTIVE_RUNNERS.append(runner)
    return runner