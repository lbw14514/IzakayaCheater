#pragma once

// obtain 分类唯一来源 后端白名单 core 自检 core 与 game_api 的方法分派都从这里取
// 前端 web/app.js 的 LIVE_CATEGORIES 是同一份的带标签副本 改这里时一并核对
// 参数 key 分类名 getAll 取全部的方法名 inRange 批量解锁方法 hasBool inRange 是否带 bool 参数
// debug 为真表示走 DaySceneDebugImpl 的调试方法 其余走 DataBaseCore 与 RunTimeStorage
#define IZ_OBTAIN_LIST(X) \
    X(badges, "GetAllBadges", NULL, false, true) \
    X(clothes, "GetAllClothes", NULL, false, true) \
    X(records, "GetAllRecords", NULL, false, true) \
    X(fishing, "GetAllFishingTrophy", NULL, false, true) \
    X(partners, "GetAllPartners", NULL, false, true) \
    X(decorations, "GetAndUseAllDecorations", NULL, false, true) \
    X(ingredients, "GetAllIngredients", "IngredientInRange", true, false) \
    X(foods, "GetAllFoods", "FoodInRange", true, false) \
    X(beverages, "GetAllBeverages", "BeverageInRange", true, false) \
    X(cookers, "GetAllCookers", "CookerInRange", true, false) \
    X(recipes, "GetAllRecipes", "RecipeInRange", true, false) \
    X(izakayas, "GetAllIzakayas", "IzakayaInRange", false, false)
