#include "config.h"
#include "json.h"
#include "util.h"
#include <fstream>
#include <sstream>
#include <shlobj.h>
#include <knownfolders.h>

static std::wstring getKnownFolder(const KNOWNFOLDERID& id) {
    PWSTR path = nullptr;
    std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &path))) {
        result = path;
        CoTaskMemFree(path);
    }
    return result;
}

std::wstring appDataDir() {
    std::wstring base = getKnownFolder(FOLDERID_RoamingAppData);
    if (base.empty()) base = L".";
    std::wstring dir = base + L"\\DonScope";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

std::wstring configFilePath() {
    return appDataDir() + L"\\config.json";
}

const wchar_t* shapeName(Shape s) {
    switch (s) {
        case Shape::Cross: return L"Cross";
        case Shape::Dot: return L"Dot";
        case Shape::Circle: return L"Circle";
        case Shape::Square: return L"Square";
        case Shape::CrossDot: return L"Cross + Dot";
        case Shape::CircleDot: return L"Circle + Dot";
        case Shape::Png: return L"PNG Image";
    }
    return L"Cross";
}

Preset Config::snapshot(const std::string& name) const {
    Preset p;
    p.name = name;
    p.shape = shape;
    p.color = color;
    p.size = size;
    p.thickness = thickness;
    p.gap = gap;
    p.opacity = opacity;
    p.outline = outline;
    p.outlineColor = outlineColor;
    p.outlineThickness = outlineThickness;
    p.centerPos = centerPos;
    p.monitorIndex = monitorIndex;
    p.posX = posX;
    p.posY = posY;
    p.pngPath = pngPath;
    return p;
}

void Config::applyPreset(const Preset& p) {
    shape = p.shape;
    color = p.color;
    size = p.size;
    thickness = p.thickness;
    gap = p.gap;
    opacity = p.opacity;
    outline = p.outline;
    outlineColor = p.outlineColor;
    outlineThickness = p.outlineThickness;
    centerPos = p.centerPos;
    monitorIndex = p.monitorIndex;
    posX = p.posX;
    posY = p.posY;
    pngPath = p.pngPath;
}

static void readColor(const json::Value* v, Color& c) {
    if (!v) return;
    if (v->type == json::Type::Number) {
        uint32_t packed = (uint32_t)v->asNum();
        unpackColor(packed, c.r, c.g, c.b);
    } else if (v->type == json::Type::Array && v->arr.size() >= 3) {
        c.r = (uint8_t)v->arr[0].asNum();
        c.g = (uint8_t)v->arr[1].asNum();
        c.b = (uint8_t)v->arr[2].asNum();
    }
}

static json::Value writeColor(const Color& c) {
    return json::Value::makeNum((double)packColor(c.r, c.g, c.b));
}

static Shape readShape(const json::Value* v, Shape def) {
    if (!v) return def;
    int n = (int)v->asNum((double)def);
    if (n < 0 || n > (int)Shape::Png) return def;
    return (Shape)n;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

Config loadConfig(const std::wstring& path, bool& ok) {
    Config cfg; // defaults
    ok = false;

    std::ifstream f(path, std::ios::binary);
    if (!f) { ok = true; return cfg; } // missing file -> defaults, not an error
    std::stringstream ss;
    ss << f.rdbuf();
    std::string text = ss.str();

    json::Value root;
    std::string err;
    if (!json::parse(text, root, &err) || !root.isObject()) return cfg;

    auto getNum = [&](const char* k, double def) -> double {
        const json::Value* v = root.find(k); return v ? v->asNum(def) : def;
    };
    auto getBool = [&](const char* k, bool def) -> bool {
        const json::Value* v = root.find(k); return v ? v->asBool(def) : def;
    };
    auto getStr = [&](const char* k) -> std::string {
        const json::Value* v = root.find(k); return v ? v->asStr() : std::string();
    };

    cfg.shape = readShape(root.find("shape"), cfg.shape);
    readColor(root.find("color"), cfg.color);
    cfg.size = clampf((float)getNum("size", cfg.size), 1.f, 400.f);
    cfg.thickness = clampf((float)getNum("thickness", cfg.thickness), 0.5f, 60.f);
    cfg.gap = clampf((float)getNum("gap", cfg.gap), 0.f, 200.f);
    cfg.opacity = clampf((float)getNum("opacity", cfg.opacity), 0.f, 1.f);
    cfg.outline = getBool("outline", cfg.outline);
    readColor(root.find("outlineColor"), cfg.outlineColor);
    cfg.outlineThickness = clampf((float)getNum("outlineThickness", cfg.outlineThickness), 0.5f, 30.f);
    cfg.pngPath = getStr("pngPath");

    cfg.centerPos = getBool("centerPos", cfg.centerPos);
    cfg.monitorIndex = (int)getNum("monitorIndex", cfg.monitorIndex);
    cfg.posX = (int)getNum("posX", cfg.posX);
    cfg.posY = (int)getNum("posY", cfg.posY);

    cfg.overlayEnabled = getBool("overlayEnabled", cfg.overlayEnabled);
    cfg.launchOnStartup = getBool("launchOnStartup", cfg.launchOnStartup);
    cfg.startMinimized = getBool("startMinimized", cfg.startMinimized);

    cfg.winPlaced = getBool("winPlaced", cfg.winPlaced);
    cfg.winMaximized = getBool("winMaximized", cfg.winMaximized);
    cfg.winX = (int)getNum("winX", cfg.winX);
    cfg.winY = (int)getNum("winY", cfg.winY);
    cfg.winW = (int)getNum("winW", cfg.winW);
    cfg.winH = (int)getNum("winH", cfg.winH);

    cfg.hotToggleOverlay = (int)getNum("hotToggleOverlay", cfg.hotToggleOverlay);
    cfg.hotToggleCross = (int)getNum("hotToggleCross", cfg.hotToggleCross);
    cfg.hotResetPos = (int)getNum("hotResetPos", cfg.hotResetPos);
    cfg.hotNextPreset = (int)getNum("hotNextPreset", cfg.hotNextPreset);

    if (const json::Value* pv = root.find("presets")) {
        if (pv->isArray()) {
            for (const auto& e : pv->arr) {
                Preset p;
                if (const json::Value* v = e.find("name")) p.name = v->asStr();
                p.shape = readShape(e.find("shape"), Shape::CrossDot);
                readColor(e.find("color"), p.color);
                if (const json::Value* v = e.find("size")) p.size = (float)v->asNum();
                if (const json::Value* v = e.find("thickness")) p.thickness = (float)v->asNum();
                if (const json::Value* v = e.find("gap")) p.gap = (float)v->asNum();
                if (const json::Value* v = e.find("opacity")) p.opacity = (float)v->asNum();
                if (const json::Value* v = e.find("outline")) p.outline = v->asBool();
                readColor(e.find("outlineColor"), p.outlineColor);
                if (const json::Value* v = e.find("outlineThickness")) p.outlineThickness = (float)v->asNum();
                if (const json::Value* v = e.find("centerPos")) p.centerPos = v->asBool();
                if (const json::Value* v = e.find("monitorIndex")) p.monitorIndex = (int)v->asNum();
                if (const json::Value* v = e.find("posX")) p.posX = (int)v->asNum();
                if (const json::Value* v = e.find("posY")) p.posY = (int)v->asNum();
                if (const json::Value* v = e.find("pngPath")) p.pngPath = v->asStr();
                cfg.presets.push_back(std::move(p));
            }
        }
    }
    cfg.activePreset = (int)getNum("activePreset", cfg.activePreset);

    ok = true;
    return cfg;
}

static void writePreset(json::Value& arr, const Preset& p) {
    json::Value e = json::Value::makeObject();
    e["name"] = json::Value::makeString(p.name);
    e["shape"] = json::Value::makeNum((double)p.shape);
    e["color"] = writeColor(p.color);
    e["size"] = json::Value::makeNum(p.size);
    e["thickness"] = json::Value::makeNum(p.thickness);
    e["gap"] = json::Value::makeNum(p.gap);
    e["opacity"] = json::Value::makeNum(p.opacity);
    e["outline"] = json::Value::makeBool(p.outline);
    e["outlineColor"] = writeColor(p.outlineColor);
    e["outlineThickness"] = json::Value::makeNum(p.outlineThickness);
    e["centerPos"] = json::Value::makeBool(p.centerPos);
    e["monitorIndex"] = json::Value::makeNum(p.monitorIndex);
    e["posX"] = json::Value::makeNum(p.posX);
    e["posY"] = json::Value::makeNum(p.posY);
    e["pngPath"] = json::Value::makeString(p.pngPath);
    arr.arr.push_back(std::move(e));
}

bool saveConfig(const Config& cfg, const std::wstring& path) {
    json::Value root = json::Value::makeObject();
    root["shape"] = json::Value::makeNum((double)cfg.shape);
    root["color"] = writeColor(cfg.color);
    root["size"] = json::Value::makeNum(cfg.size);
    root["thickness"] = json::Value::makeNum(cfg.thickness);
    root["gap"] = json::Value::makeNum(cfg.gap);
    root["opacity"] = json::Value::makeNum(cfg.opacity);
    root["outline"] = json::Value::makeBool(cfg.outline);
    root["outlineColor"] = writeColor(cfg.outlineColor);
    root["outlineThickness"] = json::Value::makeNum(cfg.outlineThickness);
    root["pngPath"] = json::Value::makeString(cfg.pngPath);

    root["centerPos"] = json::Value::makeBool(cfg.centerPos);
    root["monitorIndex"] = json::Value::makeNum(cfg.monitorIndex);
    root["posX"] = json::Value::makeNum(cfg.posX);
    root["posY"] = json::Value::makeNum(cfg.posY);

    root["overlayEnabled"] = json::Value::makeBool(cfg.overlayEnabled);
    root["launchOnStartup"] = json::Value::makeBool(cfg.launchOnStartup);
    root["startMinimized"] = json::Value::makeBool(cfg.startMinimized);

    root["winPlaced"] = json::Value::makeBool(cfg.winPlaced);
    root["winMaximized"] = json::Value::makeBool(cfg.winMaximized);
    root["winX"] = json::Value::makeNum(cfg.winX);
    root["winY"] = json::Value::makeNum(cfg.winY);
    root["winW"] = json::Value::makeNum(cfg.winW);
    root["winH"] = json::Value::makeNum(cfg.winH);

    root["hotToggleOverlay"] = json::Value::makeNum(cfg.hotToggleOverlay);
    root["hotToggleCross"] = json::Value::makeNum(cfg.hotToggleCross);
    root["hotResetPos"] = json::Value::makeNum(cfg.hotResetPos);
    root["hotNextPreset"] = json::Value::makeNum(cfg.hotNextPreset);

    json::Value arr = json::Value::makeArray();
    for (const auto& p : cfg.presets) writePreset(arr, p);
    root["presets"] = std::move(arr);
    root["activePreset"] = json::Value::makeNum(cfg.activePreset);

    std::string text = json::dump(root, 2);

    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(text.data(), (std::streamsize)text.size());
    return (bool)f;
}