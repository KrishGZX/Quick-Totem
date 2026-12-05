#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>
#include <pl/memory/Hook.hpp>
#include <pl/memory/Signature.hpp>

#include <nlohmann/json.hpp>

#include <android/log.h>
#include <dlfcn.h>

#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

namespace {

constexpr const char* kModuleId = "Quick Totem";
constexpr const char* kButtonId = "quick_totem.button";
constexpr const char* kEngineName = "libminecraftpe.so";
constexpr const char* kLogTag = "QuickTotem";

// Same as Chestplate Swapper
constexpr const char* kNormalTickSignature =
        "? ? ? FC ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 ? ? ? D1 54 D0 3B D5 F3 03 00 AA ? ? ? F9 ? ? ? F8 ? ? ? 39";
constexpr const char* kGetInventorySignature = "08 C8 42 F9 00 5D 40 F9 C0 03 5F D6";
constexpr const char* kCopyItemStackSignature =
        "FD 7B BD A9 F5 0B 00 F9 F4 4F 02 A9 FD 03 00 91 F5 03 01 AA F3 03 00 AA ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? F4 03 13 AA 88 06 08 F8 E0 03 14 AA ?? ?? ?? ?? A1 02 02 91 E0 03 14 AA ?? ?? ?? ?? F4 4F 42 A9 F5 0B 40 F9 FD 7B C3 A8 C0 03 5F D6";
constexpr const char* kDestroyItemStackSignature =
        "FF C3 00 D1 FD 7B 01 A9 F4 4F 02 A9 FD 43 00 91 54 D0 3B D5 F3 03 00 AA 49 A3 05 D0 29 E1 3F 91 88 16 40 F9 E8 07 00 F9 08 90 40 B9 09 00 00 F9 1F 05 00 31 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 28 79 68 F8 E0 1F 00 91 61 02 02 91 00 01 3F D6 08 00 80 12 E0 03 13 AA 68 92 00 B9 ?? ?? ?? ?? 88 16 40 F9 E9 07 40 F9 1F 01 09 EB ?? ?? ?? ?? F4 4F 42 A9 FD 7B 41 A9 FF C3 00 91 C0 03 5F D6";
constexpr const char* kGetTypeNameSignature =
        "FD 7B BE A9 F4 4F 01 A9 FD 03 00 91 F3 03 08 AA 08 04 40 F9 7F 7E 00 A9 7F 0A 00 F9 08 02 00 B4 14 01 40 F9 D4 01 00 B4 E0 03 14 AA ?? ?? ?? ?? C0 00 00 B4 ?? ?? ?? ?? E1 03 00 AA E0 03 13 AA ?? ?? ?? ?? ?? ?? ?? ?? E0 03 14 AA ?? ?? ?? ?? E1 03 00 AA E0 03 13 AA ?? ?? ?? ?? F4 4F 41 A9 FD 7B C2 A8 C0 03 5F D6";
constexpr const char* kBeginLegacyRequestSignature =
        "FD 7B BE A9 F4 4F 01 A9 FD 03 00 91 F3 03 08 AA A0 01 00 B4 F4 03 00 AA ?? ?? ?? ?? 40 01 00 36 E0 03 14 AA ?? ?? ?? ?? E0 00 00 B4 08 00 40 F9 01 2D 40 F9 E8 03 13 AA F4 4F 41 A9 FD 7B C2 A8 20 00 1F D6 ?? ?? ?? ?? ?? ?? ?? ?? 73 12 00 F9 68 02 00 F9 28 00 80 52 68 C2 00 39 F4 4F 41 A9 FD 7B C2 A8 C0 03 5F D6";
constexpr const char* kUpdateTransactionsSignature =
        "FD 7B BD A9 FC 57 01 A9 F4 4F 02 A9 FD 03 00 91 FF 83 0A D1 55 D0 3B D5 F3 03 00 AA 00 60 27 91 A8 16 40 F9 A8 83 1F F8 ?? ?? ?? ?? 08 00 40 F9 68 08 00 B4 F4 03 00 AA E0 03 13 AA ?? ?? ?? ?? 08 00 40 F9 08 F9 44 F9 00 01 3F D6 C0 00 00 36 E0 03 13 AA ?? ?? ?? ?? 60 00 00 36 60 62 27 91 ?? ?? ?? ?? 88 02 40 F9 A8 06 00 B4 E0 03 13 AA ?? ?? ?? ?? 08 00 40 F9 08 F9 44 F9 00 01 3F D6";
constexpr const char* kAddInventoryActionSignature =
        "FD 7B BD A9 F5 0B 00 F9 F4 4F 02 A9 FD 03 00 91 F3 03 00 AA 00 00 40 F9 F4 03 02 2A F5 03 01 AA ? ? ? ? ? ? ? ? 08 00 40 F9 08 15 40 F9 00 01 3F D6 ? ? ? ? E0 03 13 AA E1 03 15 AA ? ? ? ? ? ? ? ? A0 C2 02 91 A1 22 05 91 ? ? ? ? ? ? ? ? 60 06 40 F9 ? ? ? ?";
constexpr const char* kDestroyInventoryActionSignature =
        "FF 43 01 D1 FD 7B 01 A9 F8 5F 02 A9 F6 57 03 A9 F4 4F 04 A9 FD 43 00 91 55 D0 3B D5 F3 03 00 AA ?? ?? ?? ?? ?? ?? ?? ?? A8 16 40 F9 ?? ?? ?? ?? ?? ?? ?? ?? E8 07 00 F9 08 D8 41 B9 17 A4 00 F9 1F 05 00 31 ?? ?? ?? ?? C8 7A 68 F8 E0 13 00 91 61 22 07 91 00 01 3F D6 18 00 80 12 60 22 05 91 78 DA 01 B9 ?? ?? ?? ?? F4 03 13 AA 97 0E 0B F8 88 92 40 B9 1F 05 00 31 ?? ?? ?? ?? C8 7A 68 F8";
constexpr const char* kCopyItemStackBaseSignature =
        "FF C3 01 D1 FD 7B 02 A9 F9 1B 00 F9 F8 5F 04 A9 F6 57 05 A9 F4 4F 06 A9 FD 83 00 91 57 D0 3B D5 F3 03 00 AA E0 03 01 AA E8 16 40 F9 F4 03 01 AA A8 83 1F F8 E8 23 00 91 ?? ?? ?? ?? 82 8A 40 39 E1 23 00 91 E0 03 13 AA ?? ?? ?? ?? E0 0B 40 F9 80 00 00 B4 08 00 40 F9 08 49 40 F9 00 01 3F D6 ?? ?? ?? ?? ?? ?? ?? ?? 60 62 00 91 68 02 00 F9 7F 4A 00 39 ?? ?? ?? ?? F8 03 13 AA 1F 8F 03 F8";

// TODO: Verify/replace with your build's GetOffhand signature (or use GetArmor/Player offhand helper if available)
constexpr const char* kGetOffhandSignature = "";

using NormalTickFn = void (*)(void*);
using GetInventoryFn = void* (*)(void*);
using GetOffhandFn = const void* (*)(void*);
using CopyItemStackFn = void (*)(void*, const void*);
using DestroyItemStackFn = void (*)(void*);
using GetTypeNameFn = std::string (*)(const void*);
using UpdateTransactionsFn = void (*)(void*);
using AddInventoryActionFn = void (*)(void*, const void*, bool);
using DestroyInventoryActionFn = void (*)(void*);

NormalTickFn g_tickOriginal = nullptr;
GetInventoryFn g_getInventory = nullptr;
GetOffhandFn g_getOffhand = nullptr;
CopyItemStackFn g_copyItemStack = nullptr;
DestroyItemStackFn g_destroyItemStack = nullptr;
GetTypeNameFn g_getTypeName = nullptr;
UpdateTransactionsFn g_updateTransactions = nullptr;
AddInventoryActionFn g_addInventoryAction = nullptr;
DestroyInventoryActionFn g_destroyInventoryAction = nullptr;
CopyItemStackFn g_copyItemStackBase = nullptr;

struct LegacyRequestScope {
    std::function<void()> action;
    bool invoke;

    LegacyRequestScope() = delete;
    LegacyRequestScope(const LegacyRequestScope&) = delete;
    LegacyRequestScope& operator=(const LegacyRequestScope&) = delete;
    LegacyRequestScope(LegacyRequestScope&&) = delete;
    LegacyRequestScope& operator=(LegacyRequestScope&&) = delete;

    ~LegacyRequestScope() {
        if (invoke) action();
    }
};

static_assert(sizeof(std::function<void()>) == 48);
static_assert(offsetof(LegacyRequestScope, invoke) == 48);
static_assert(sizeof(LegacyRequestScope) == 64);
static_assert(alignof(LegacyRequestScope) == 16);

using BeginLegacyRequestFn = LegacyRequestScope (*)(void*);
BeginLegacyRequestFn g_beginLegacyRequest = nullptr;

struct ItemStack {
    alignas(8) std::byte storage[152];

    explicit ItemStack(const void* source) { g_copyItemStack(this, source); }
    ItemStack(const ItemStack& other) : ItemStack(other.storage) {}
    ItemStack& operator=(const ItemStack&) = delete;
    ItemStack(ItemStack&&) = delete;
    ItemStack& operator=(ItemStack&&) = delete;
    ~ItemStack() { g_destroyItemStack(this); }
};

static_assert(sizeof(ItemStack) == 152);
static_assert(alignof(ItemStack) == 8);

struct InventoryAction {
    alignas(16) std::byte storage[0x1e0];

    InventoryAction(int slot, const ItemStack& oldStack, const ItemStack& newStack) {
        std::memset(storage, 0, 16);
        storage[4] = static_cast<std::byte>(120);
        std::memcpy(storage + 12, &slot, sizeof(slot));
        g_copyItemStackBase(storage + 0x10, &oldStack);
        g_copyItemStackBase(storage + 0x60, &newStack);
        g_copyItemStack(storage + 0xb0, &oldStack);
        g_copyItemStack(storage + 0x148, &newStack);
    }

    InventoryAction(const InventoryAction&) = delete;
    InventoryAction& operator=(const InventoryAction&) = delete;
    ~InventoryAction() { g_destroyInventoryAction(this); }
};

static_assert(sizeof(InventoryAction) == 0x1e0);

std::atomic<bool> g_enabled{true};
std::atomic<bool> g_ready{false};
std::atomic<bool> g_totemRequested{false};
std::atomic<bool> g_showButton{true};
std::atomic<int> g_totemKeybind{0};
std::mutex g_tickMutex;
std::mutex g_menuMutex;
std::filesystem::path g_configPath;
std::filesystem::path g_runtimeErrorPath;
std::mutex g_configMutex;
std::mutex g_runtimeMutex;
constexpr std::size_t kRuntimeLogCap = 64 * 1024;
std::string g_modId;
bool g_moduleRegistered = false;
bool g_buttonRegistered = false;
int g_exceptionLogCount = 0;
const char* g_runtimeStage = "idle";

void logMessage(int priority, const char* format, ...) {
    char message[512];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(message, sizeof(message), format, arguments);
    va_end(arguments);
    __android_log_print(priority, kLogTag, "%s", message);
    if (g_runtimeErrorPath.empty()) return;
    std::lock_guard lock(g_runtimeMutex);
    std::error_code error;
    const auto size = std::filesystem::exists(g_runtimeErrorPath, error)
            ? std::filesystem::file_size(g_runtimeErrorPath, error)
            : 0;
    if (!error && size >= kRuntimeLogCap) return;
    std::ofstream out(g_runtimeErrorPath, std::ios::app);
    if (out) out << message << '\n';
}

void resetRuntimeLog() {
    if (g_runtimeErrorPath.empty()) return;
    std::ofstream out(g_runtimeErrorPath, std::ios::trunc);
    if (out) out << "Quick Totem runtime diagnostics\n";
}

void logError(const char* message) {
    logMessage(ANDROID_LOG_ERROR, "Runtime error: %s", message);
}

bool parseKeybind(const std::string& text, int& value) {
    if (text.empty()) return false;
    int parsed = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size() || parsed < 0 || parsed > 512) {
        return false;
    }
    value = parsed;
    return true;
}

bool saveConfigToDisk() {
    std::lock_guard lock(g_configMutex);
    if (g_configPath.empty()) return false;
    std::error_code error;
    std::filesystem::create_directories(g_configPath.parent_path(), error);
    if (error) return false;
    const auto temporary = g_configPath.parent_path() / "config.json.tmp";
    {
        std::ofstream out(temporary, std::ios::trunc);
        if (!out) return false;
        const nlohmann::json json = {
                {"enabled", g_enabled.load()},
                {"showButton", g_showButton.load()},
                {"totemKeybind", g_totemKeybind.load()},
        };
        out << json.dump(2) << '\n';
        out.flush();
        if (!out) {
            out.close();
            std::filesystem::remove(temporary, error);
            return false;
        }
    }
    std::filesystem::rename(temporary, g_configPath, error);
    return !error;
}

void loadConfigFromDisk() {
    bool enabled = true;
    bool showButton = true;
    int keybind = 0;
    std::error_code error;
    const bool existed = std::filesystem::exists(g_configPath, error);
    if (existed) {
        try {
            std::ifstream in(g_configPath);
            if (!in) throw std::runtime_error("cannot open config.json");
            const auto json = nlohmann::json::parse(in, nullptr, true, true);
            if (json.contains("enabled")) enabled = json.at("enabled").get<bool>();
            if (json.contains("showButton")) showButton = json.at("showButton").get<bool>();
            if (json.contains("totemKeybind")) {
                const int parsed = json.at("totemKeybind").get<int>();
                if (parsed >= 0 && parsed <= 512) keybind = parsed;
            }
        } catch (const std::exception& exception) {
            logMessage(ANDROID_LOG_WARN, "WARN config: reset invalid config: %s", exception.what());
        }
    }
    g_enabled.store(enabled);
    g_showButton.store(showButton);
    g_totemKeybind.store(keybind);
    if (!enabled) g_totemRequested.store(false);
    if (!existed) saveConfigToDisk();
}

std::byte* bytes(void* pointer) {
    return static_cast<std::byte*>(pointer);
}

void* stackItem(const void* stack) {
    if (!stack) return nullptr;
    auto* counter = *reinterpret_cast<void* const*>(static_cast<const std::byte*>(stack) + 8);
    return counter ? *reinterpret_cast<void**>(counter) : nullptr;
}

std::string typeName(const void* stack) {
    return stack ? g_getTypeName(stack) : std::string();
}

bool stackHasItem(const void* stack) {
    if (!stack) return false;
    const auto* raw = static_cast<const unsigned char*>(stack);
    return raw[0x23] != 0 && raw[0x22] != 0 && stackItem(stack) != nullptr;
}

std::string_view baseItemName(const std::string& name) {
    const auto separator = name.rfind(':');
    return separator == std::string::npos
            ? std::string_view(name)
            : std::string_view(name).substr(separator + 1);
}

bool isTotem(const void* stack) {
    return stackHasItem(stack) && baseItemName(typeName(stack)) == "totem_of_undying";
}

const void* inventoryItem(void* inventory, int slot) {
    using Fn = const void* (*)(const void*, int);
    auto* vtable = *reinterpret_cast<void***>(inventory);
    return reinterpret_cast<Fn>(vtable[8])(inventory, slot);
}

void setInventoryItem(void* inventory, int slot, const void* stack) {
    using Fn = void (*)(void*, int, const void*);
    auto* vtable = *reinterpret_cast<void***>(inventory);
    reinterpret_cast<Fn>(vtable[13])(inventory, slot, stack);
}

void setOffhand(void* player, const void* stack) {
    // TODO: Confirm offhand setter vtable index / method on your target Bedrock version
    using Fn = void (*)(void*, int, const void*);
    auto* vtable = *reinterpret_cast<void***>(player);
    reinterpret_cast<Fn>(vtable[72])(player, /*offhandSlot*/ 1, stack);
}

bool netManagerEnabled(void* manager) {
    using Fn = bool (*)(void*);
    auto* vtable = *reinterpret_cast<void***>(manager);
    return reinterpret_cast<Fn>(vtable[2])(manager);
}

bool netManagerAllowsTransactions(void* manager) {
    using Fn = bool (*)(void*);
    auto* vtable = *reinterpret_cast<void***>(manager);
    return reinterpret_cast<Fn>(vtable[5])(manager);
}

void*& currentTransaction(void* player) {
    return *reinterpret_cast<void**>(bytes(player) + 0x9e0);
}

void requestTotem(const char* source) {
    if (!g_enabled.load(std::memory_order_acquire)) return;
    if (!g_ready.load(std::memory_order_acquire)) return;
    g_totemRequested.store(true, std::memory_order_release);
    logMessage(ANDROID_LOG_INFO, "Quick Totem triggered from %s", source);
}

void refreshButton() {
    std::lock_guard lock(g_menuMutex);
    if (!g_showButton.load(std::memory_order_acquire)) {
        if (g_buttonRegistered) {
            pl::modmenu::unregisterButton(kButtonId);
            g_buttonRegistered = false;
        }
        return;
    }
    if (g_buttonRegistered) return;
    pl::modmenu::ButtonInfo info;
    info.buttonId = kButtonId;
    info.moduleId = kModuleId;
    info.displayName = kModuleId;
    info.modId = g_modId;
    info.behavior = pl::modmenu::ButtonBehavior::Hold;
    info.defaultVisible = true;
    info.normalBgColor = 1;
    info.activeBgColor = 1;
    info.borderColor = 1;
    info.widthScale = 1.0f;
    info.heightScale = 1.0f;
    info.onEvent = [](std::string_view, pl::modmenu::ButtonEvent event, float) {
        if (event == pl::modmenu::ButtonEvent::Down ||
            event == pl::modmenu::ButtonEvent::Click) {
            requestTotem("button");
        }
    };
    if (pl::modmenu::registerButton(info)) {
        g_buttonRegistered = true;
    }
}

void addAction(void* player, int slot, const ItemStack& oldStack, const ItemStack& newStack) {
    InventoryAction action(slot, oldStack, newStack);
    g_addInventoryAction(bytes(player) + 0x9d8, &action, false);
}

int findEmptyHotbarSlot(void* inventory) {
    for (int slot = 0; slot < 9; ++slot) {
        if (!stackHasItem(inventoryItem(inventory, slot))) {
            return slot;
        }
    }
    return -1;
}

int findTotemSlot(void* inventory) {
    // Check hotbar (0..8) first, then main inventory (9..35)
    for (int slot = 0; slot < 36; ++slot) {
        if (isTotem(inventoryItem(inventory, slot))) {
            return slot;
        }
    }
    return -1;
}

void equipTotemToOffhand(void* player) {
    g_runtimeStage = "check offhand";
    const void* offhand = g_getOffhand ? g_getOffhand(player) : nullptr;

    // Rule: Agar off-hand mein pehle se totem hai toh kuch nahi hoga
    if (isTotem(offhand)) {
        logMessage(ANDROID_LOG_INFO, "Offhand already has a totem; doing nothing");
        return;
    }

    void* inventory = g_getInventory(player);
    if (!inventory) {
        logError("Quick Totem blocked: player inventory unavailable");
        return;
    }

    g_runtimeStage = "find totem";
    const int totemSlot = findTotemSlot(inventory);
    if (totemSlot < 0) {
        logMessage(ANDROID_LOG_INFO, "No totem found in hotbar or inventory");
        return;
    }

    auto* manager = *reinterpret_cast<void**>(bytes(player) + 0xa20);
    if (!manager || !netManagerEnabled(manager)) {
        logError("Quick Totem blocked: item stack net manager unavailable");
        return;
    }
    if (currentTransaction(player) || *reinterpret_cast<void**>(bytes(manager) + 0x60)) {
        logError("Quick Totem blocked: transaction already active");
        return;
    }

    g_runtimeStage = "begin legacy request";
    auto* legacyRequestId = reinterpret_cast<std::int32_t*>(bytes(manager) + 0x50);
    const std::int32_t previousRequestId = *legacyRequestId;
    auto scope = g_beginLegacyRequest(player);
    if (*legacyRequestId == 0 || *legacyRequestId == previousRequestId ||
        !netManagerAllowsTransactions(manager)) {
        logError("Quick Totem blocked: legacy request not allowed");
        return;
    }

    ItemStack totemStack(inventoryItem(inventory, totemSlot));
    ItemStack previousOffhand(offhand);

    // Agar totem main inventory (9..35) mein hai aur hotbar mein empty slot khali hai,
    // toh hotbar slot ko bhi sync karke off-hand mein move karte hain
    const int emptyHotbar = (totemSlot >= 9) ? findEmptyHotbarSlot(inventory) : -1;
    if (emptyHotbar >= 0) {
        ItemStack emptyHotbarStack(inventoryItem(inventory, emptyHotbar));
        setInventoryItem(inventory, emptyHotbar, &totemStack);
        addAction(player, emptyHotbar, emptyHotbarStack, totemStack);
        setInventoryItem(inventory, totemSlot, &emptyHotbarStack);
        addAction(player, totemSlot, totemStack, emptyHotbarStack);
    } else {
        setInventoryItem(inventory, totemSlot, &previousOffhand);
        addAction(player, totemSlot, totemStack, previousOffhand);
    }

    g_runtimeStage = "set offhand";
    setOffhand(player, &totemStack);
    addAction(player, /*offhandSlot*/ 1, previousOffhand, totemStack);

    g_runtimeStage = "flush transaction";
    if (currentTransaction(player)) {
        g_updateTransactions(player);
    }
    logMessage(ANDROID_LOG_INFO, "Equipped totem to offhand from slot %d", totemSlot);
}

void gameTick(void* player) {
    if (!player) return;
    if (g_totemRequested.exchange(false, std::memory_order_acq_rel)) {
        equipTotemToOffhand(player);
    }
    refreshButton();
    g_runtimeStage = "idle";
}

void tickDetour(void* player) {
    if (g_tickOriginal) g_tickOriginal(player);
    std::lock_guard lock(g_tickMutex);
    if (!g_enabled.load(std::memory_order_acquire) ||
        !g_ready.load(std::memory_order_acquire)) {
        return;
    }
    try {
        gameTick(player);
    } catch (const std::exception& error) {
        g_totemRequested.store(false, std::memory_order_release);
        if (g_exceptionLogCount < 8) {
            ++g_exceptionLogCount;
            logMessage(ANDROID_LOG_ERROR, "Error during %s: %s", g_runtimeStage, error.what());
        }
    } catch (...) {
        g_totemRequested.store(false, std::memory_order_release);
    }
}

struct Addresses {
    uintptr_t tick{};
    uintptr_t getInventory{};
    uintptr_t getOffhand{};
    uintptr_t copyItemStack{};
    uintptr_t destroyItemStack{};
    uintptr_t getTypeName{};
    uintptr_t beginLegacyRequest{};
    uintptr_t updateTransactions{};
    uintptr_t addInventoryAction{};
    uintptr_t destroyInventoryAction{};
    uintptr_t copyItemStackBase{};
};

bool resolveAddresses(Addresses& addresses) {
    const std::array<std::string, 10> patterns{
            kNormalTickSignature,          kGetInventorySignature,
            kCopyItemStackSignature,       kDestroyItemStackSignature,
            kGetTypeNameSignature,         kBeginLegacyRequestSignature,
            kUpdateTransactionsSignature,  kA
