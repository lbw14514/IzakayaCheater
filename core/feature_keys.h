#pragma once

// 运行时特性名唯一来源 core 的特性表 后端的开关白名单 主程序的热键都从这里取
// 顺序就是 Ctrl+1 起的全局热键顺序 增删特性只改这一处
// 参数 key 标识符 id core 里的 FeatureId hasValue 是否带倍率值 defaultValue 倍率初值
#define IZ_FEATURE_LIST(X) \
    X(freeze_day, F_FREEZE_DAY, false, 0.0f) \
    X(freeze_night, F_FREEZE_NIGHT, false, 0.0f) \
    X(max_combo, F_MAX_COMBO, false, 0.0f) \
    X(lock_patience, F_LOCK_PATIENCE, false, 0.0f) \
    X(max_mood, F_MAX_MOOD, false, 0.0f) \
    X(instant_cook, F_INSTANT_COOK, false, 0.0f) \
    X(perfect_qte, F_PERFECT_QTE, false, 0.0f) \
    X(infinite_exp, F_INFINITE_EXP, false, 0.0f) \
    X(money_multiplier, F_MONEY_MULT, true, 2.0f) \
    X(pickup_multiplier, F_PICKUP_MULT, true, 2.0f) \
    X(exp_multiplier, F_EXP_MULT, true, 2.0f) \
    X(move_speed_multiplier, F_MOVE_SPEED, true, 2.0f) \
    X(game_speed, F_GAME_SPEED, true, 2.0f)

// 暂停时间不走 core 的 FEATURE 命令 单独一条 IPC 命令 热键排在第一位
#define IZ_FEATURE_FREEZE_TIME "freeze_time"
