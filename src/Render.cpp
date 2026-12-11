#include "Overview.hpp"
#include "Globals.hpp"
#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>
#include <hyprland/src/render/Context.hpp>
#include <hyprland/src/helpers/memory/Memory.hpp>
#include <hyprland/src/config/shared/complex/ComplexDataTypes.hpp>
#include <hyprland/src/render/pass/RectPassElement.hpp>
#include <hyprland/src/render/pass/TexPassElement.hpp>
#include <hyprland/src/render/Texture.hpp>
#include <map>
#include <string>
#include <hyprland/src/render/pass/BorderPassElement.hpp>
#include <hyprland/src/render/pass/SurfacePassElement.hpp>
#include <hyprland/src/render/pass/RendererHintsPassElement.hpp>
#include <hyprland/src/state/WorkspaceState.hpp>
#include <hyprland/src/desktop/state/WindowState.hpp>
#include <hyprlang.hpp>
#include <hyprutils/utils/ScopeGuard.hpp>
#include <algorithm>
#include <climits>


static Render::CRenderContext* g_overviewContext = nullptr;

static Render::CRenderContext& overviewContext() {
    return g_overviewContext ? *g_overviewContext : g_pHyprRenderer->context();
}

static Render::CRenderPass& overviewPass() {
    return Render::IHyprRenderer::currentPass(overviewContext());
}

void renderRect(CBox box, CHyprColor color) {
    CRectPassElement::SRectData rectdata;
    rectdata.color = color;
    rectdata.box = box;
    overviewPass().add(makeUnique<CRectPassElement>(rectdata));
}

void renderRectWithBlur(CBox box, CHyprColor color) {
    CRectPassElement::SRectData rectdata;
    rectdata.color = color;
    rectdata.box = box;
    rectdata.blur = true;
    overviewPass().add(makeUnique<CRectPassElement>(rectdata));
}

void renderBorder(CBox box, const Config::CGradientValueData& gradient, int size) {
    CBorderPassElement::SBorderData data;
    data.box = box;
    data.grad1 = gradient;
    data.round = 0;
    data.a = 1.f;
    data.borderSize = size;
    overviewPass().add(makeUnique<CBorderPassElement>(data));
}


// Workspace number labels, drawn centered above each workspace box.
// The label band (logical px) is carved out of the panel height, so panelHeight is unchanged.
static constexpr double WS_LABEL_HEIGHT = 24.0;
static constexpr int    WS_LABEL_FONT   = 12;

// Rendered text textures, cached per text/size/colour. Intentionally never freed:
// destroying GL textures during static teardown (plugin unload) is not safe.
static SP<Render::ITexture> workspaceLabelTexture(const std::string& text, int px, bool active) {
    static auto* cache = new std::map<std::string, SP<Render::ITexture>>();
    const std::string key = text + "|" + std::to_string(px) + "|" + (active ? "a" : "i");
    if (auto it = cache->find(key); it != cache->end()) return it->second;
    const CHyprColor color = active ? CHyprColor(1.0, 1.0, 1.0, 1.0) : CHyprColor(1.0, 1.0, 1.0, 0.72);
    auto tex = g_pHyprRenderer->renderText(text, color, px, false, "Sans", 0, active ? 700 : 500);
    if (cache->size() > 128) cache->clear();
    (*cache)[key] = tex;
    return tex;
}

static void renderWorkspaceLabel(const std::string& text, bool active, const CBox& wsBox, double scale, const CBox& clip) {
    const double bandPx = WS_LABEL_HEIGHT * scale;
    auto tex = workspaceLabelTexture(text, std::round(WS_LABEL_FONT * scale), active);
    if (!tex || !tex->ok() || tex->m_size.x < 1 || tex->m_size.y < 1) return;

    const double padX = 8 * scale, padY = 2 * scale;
    CBox texBox = {wsBox.x + (wsBox.w - tex->m_size.x) / 2.0, wsBox.y - bandPx + (bandPx - tex->m_size.y) / 2.0, tex->m_size.x, tex->m_size.y};
    CBox pill   = {texBox.x - padX, texBox.y - padY, texBox.w + 2 * padX, texBox.h + 2 * padY};
    renderRect(pill, CHyprColor(0.0, 0.0, 0.0, active ? 0.45 : 0.30));

    CTexPassElement::SRenderData data;
    data.tex     = tex;
    data.box     = texBox;
    data.a       = 1.F;
    data.clipBox = clip;
    overviewPass().add(makeUnique<CTexPassElement>(data));
}


// ---- Angled cards (Omarchy theme-switcher style) ----
// Each thumbnail is masked to a parallelogram whose top edge is shifted right,
// like the picker's slices (skewOffset 28 on a 432px slice, ~6.5% of height).
// The focused workspace is full size with an accent border; the others are
// slightly smaller and dimmed. Thumbnails never overlap.
static constexpr double ANGLED_SKEW_RATIO     = 28.0 / 432.0;
static constexpr double ANGLED_INACTIVE_SCALE = 0.86;
static constexpr float  ANGLED_INACTIVE_DIM   = 0.40;

// Horizontal strips approximating the parallelogram: each strip is a plain box,
// so it can be used as a scissor clipBox. One strip per ~1px of horizontal travel.
static std::vector<CBox> angledStrips(const CBox& box, double skew) {
    std::vector<CBox> out;
    const int n = std::clamp((int)std::ceil(skew), 1, 48);
    for (int i = 0; i < n; i++) {
        const double y0 = std::round(box.y + box.h * i / n);
        const double y1 = std::round(box.y + box.h * (i + 1) / n);
        if (y1 <= y0) continue;
        const double t     = ((y0 + y1) / 2.0 - box.y) / box.h;
        const double left  = std::round(box.x + skew * (1.0 - t));
        const double right = std::round(box.x + box.w - skew * t);
        out.push_back(CBox{left, y0, right - left, y1 - y0});
    }
    return out;
}

static void renderAngledBorder(const std::vector<CBox>& strips, const CBox& box, double skew, double bw, CHyprColor color) {
    if (strips.empty() || bw <= 0) return;
    for (const auto& st : strips) {
        renderRect(CBox{st.x, st.y, bw, st.h}, color);
        renderRect(CBox{st.x + st.w - bw, st.y, bw, st.h}, color);
    }
    renderRect(CBox{std::round(box.x + skew), box.y, std::round(box.w - skew), bw}, color);
    renderRect(CBox{box.x, box.y + box.h - bw, std::round(box.w - skew), bw}, color);
}

static CHyprColor hyprActiveBorderColor() {
    static auto PACTIVE = CConfigValue<Config::IComplexConfigValue>("general:col.active_border");
    if (PACTIVE.good()) {
        const auto base = PACTIVE.ptr();
        if (base && base->getDataType() == Config::CVD_TYPE_GRADIENT) {
            const auto* grad = static_cast<Config::CGradientValueData*>(base);
            if (!grad->m_colors.empty()) return grad->m_colors[0];
        }
    }
    return CHyprColor(0.9, 0.76, 0.49, 1.0);
}

void renderWindowStub(PHLWINDOW pWindow, PHLMONITOR pMonitor, PHLWORKSPACE pWorkspaceOverride, CBox rectOverride, CBox clipBox, const Time::steady_tp& time) {
    if (!pWindow || !pMonitor || !pWorkspaceOverride) return;
    if (!pWindow->mapped() || !pWindow->wlSurface() || !pWindow->wlSurface()->resource()) return;

    Render::SRenderModifData renderModif;

    const auto oRealPosition = pWindow->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
    const auto oSize = pWindow->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
    const float    logicalW = std::max((float)oSize.x, 5.F);
    const float    scaleMod = rectOverride.w / std::max(logicalW * pMonitor->m_scale, 5.F);
    if (!(scaleMod > 0.F) || !(rectOverride.w > 0 && rectOverride.h > 0)) return;

    const Vector2D logicalTL = oRealPosition + pWindow->presentation().floatingOffset();
    const Vector2D scaledTL  = (logicalTL - pMonitor->m_position) * pMonitor->m_scale;
    const Vector2D translate = rectOverride.pos() / scaleMod - scaledTL;

    renderModif.modifs.push_back(std::make_pair(Render::SRenderModifData::eRenderModifType::RMOD_TYPE_TRANSLATE, std::any(translate)));
    renderModif.modifs.push_back(std::make_pair(Render::SRenderModifData::eRenderModifType::RMOD_TYPE_SCALE, std::any(scaleMod)));
    renderModif.enabled = true;

    overviewPass().add(makeUnique<CRendererHintsPassElement>(CRendererHintsPassElement::SData{.renderModif = renderModif}));
    Hyprutils::Utils::CScopeGuard x([] {
        overviewPass().add(makeUnique<CRendererHintsPassElement>(CRendererHintsPassElement::SData{.renderModif = Render::SRenderModifData{}}));
    });

    g_pHyprRenderer->damageWindow(pWindow);

    CSurfacePassElement::SRenderData renderdata = {pMonitor, time};
    renderdata.pos                  = oRealPosition + pWindow->presentation().floatingOffset();
    renderdata.w                    = std::max(oSize.x, 5.0);
    renderdata.h                    = std::max(oSize.y, 5.0);
    renderdata.surface              = pWindow->wlSurface()->resource();
    renderdata.dontRound            = Fullscreen::controller()->isFullscreen(pWindow, Fullscreen::FSMODE_FULLSCREEN);
    renderdata.fadeAlpha            = 1.F;
    renderdata.alpha                = 0.999F;
    renderdata.decorate             = false;
    renderdata.rounding             = renderdata.dontRound ? 0 : pWindow->presentation().rounding() * scaleMod * pMonitor->m_scale;
    renderdata.roundingPower        = renderdata.dontRound ? 2.0F : pWindow->presentation().roundingPower();
    renderdata.blur                 = false;
    renderdata.pWindow              = pWindow;
    renderdata.clipBox              = clipBox;
    renderdata.useNearestNeighbor   = false;
    renderdata.squishOversized      = true;
    renderdata.surfaceCounter       = 0;

    pWindow->wlSurface()->resource()->breadthfirst(
        [&renderdata, &pWindow](SP<CWLSurfaceResource> s, const Vector2D& offset, void* data) {
            if (!s || !s->m_current.texture)
                return;

            if (s->m_current.size.x < 1 || s->m_current.size.y < 1)
                return;

            renderdata.localPos    = offset;
            renderdata.texture     = s->m_current.texture;
            renderdata.surface     = s;
            renderdata.mainSurface = s == pWindow->wlSurface()->resource();
            overviewPass().add(makeUnique<CSurfacePassElement>(renderdata));
            renderdata.surfaceCounter++;
        },
        nullptr);
}

void renderLayerStub(PHLLS pLayer, PHLMONITOR pMonitor, CBox rectOverride, CBox clipBox, const Time::steady_tp& time) {
    if (!pLayer || !pMonitor) return;

    if (!pLayer->mapped() || !pLayer->m_layerSurface || !pLayer->wlSurface() || !pLayer->wlSurface()->resource()) return;

    Vector2D oRealPosition = pLayer->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
    Vector2D oSize = pLayer->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT);

    // rectOverride is in physical pixels, layer geometry is logical: convert like renderWindowStub does
    const float curScaling = rectOverride.w / std::max(oSize.x * pMonitor->m_scale, 1.0);
    if (!(curScaling > 0.F) || !(rectOverride.w > 0 && rectOverride.h > 0)) return;

    Render::SRenderModifData renderModif;

    renderModif.modifs.push_back(std::make_pair(Render::SRenderModifData::eRenderModifType::RMOD_TYPE_TRANSLATE, std::any((rectOverride.pos() / curScaling) - (oRealPosition - pMonitor->m_position) * pMonitor->m_scale)));
    renderModif.modifs.push_back(std::make_pair(Render::SRenderModifData::eRenderModifType::RMOD_TYPE_SCALE, std::any(curScaling)));
    renderModif.enabled = true;

    overviewPass().add(makeUnique<CRendererHintsPassElement>(CRendererHintsPassElement::SData{.renderModif = renderModif}));
    Hyprutils::Utils::CScopeGuard x([] {
        overviewPass().add(makeUnique<CRendererHintsPassElement>(CRendererHintsPassElement::SData{.renderModif = Render::SRenderModifData{}}));
    });

    CSurfacePassElement::SRenderData renderdata = {pMonitor, time, oRealPosition};
    renderdata.fadeAlpha                        = 1.F;
    renderdata.alpha                            = 0.999F;
    renderdata.blur                             = false;
    renderdata.surface                          = pLayer->wlSurface()->resource();
    renderdata.decorate                         = false;
    renderdata.w                                = oSize.x;
    renderdata.h                                = oSize.y;
    renderdata.pLS                              = pLayer;
    renderdata.clipBox                          = clipBox;
    renderdata.surfaceCounter                   = 0;

    pLayer->wlSurface()->resource()->breadthfirst(
        [&renderdata, &pLayer](SP<CWLSurfaceResource> s, const Vector2D& offset, void* data) {
            if (!s || !s->m_current.texture)
                return;

            if (s->m_current.size.x < 1 || s->m_current.size.y < 1)
                return;

            renderdata.localPos    = offset;
            renderdata.texture     = s->m_current.texture;
            renderdata.surface     = s;
            renderdata.mainSurface = s == pLayer->wlSurface()->resource();
            overviewPass().add(makeUnique<CSurfacePassElement>(renderdata));
            renderdata.surfaceCounter++;
        },
        &renderdata);
}

// NOTE: rects and clipbox positions are relative to the monitor, while damagebox and layers are not, what the fuck? xd
void CHyprspaceWidget::draw(Render::CRenderContext& ctx) {
    g_overviewContext = &ctx;
    Hyprutils::Utils::CScopeGuard resetContext([] { g_overviewContext = nullptr; });

    workspaceBoxes.clear();

    if (!active && !curYOffset->isBeingAnimated()) return;

    auto owner = getOwner();

    if (!owner) return;

    // Full-monitor clip in monitor-local coords. Never use default CBox() to "clear" clipBox —
    // hyprutils::CBox() only sets w/h to 0 and leaves x/y uninitialized, which corrupts scissor state.
    const CBox monitorClip = {{0, 0}, owner->m_transformedSize};

    const auto time = Time::steadyNow();

    owner->m_blurFBShouldRender = true;

    int bottomInvert = 1;
    if (config.onBottom->value()) bottomInvert = -1;

    // Background box
    CBox widgetBox = {owner->m_position.x, owner->m_position.y + (config.onBottom->value() * (owner->m_transformedSize.y - ((config.panelHeight->value() + config.reservedArea->value()) * owner->m_scale))) - (bottomInvert * curYOffset->value()), owner->m_transformedSize.x, (config.panelHeight->value() + config.reservedArea->value()) * owner->m_scale}; //TODO: update size on monitor change

    // set widgetBox relative to current monitor for rendering panel
    widgetBox.x -= owner->m_position.x;
    widgetBox.y -= owner->m_position.y;

    overviewContext().m_data.clipBox = monitorClip;

    if (!config.disableBlur->value()) {
        renderRectWithBlur(widgetBox, config.panelBaseColor->value());
    }
    else {
        renderRect(widgetBox, config.panelBaseColor->value());
    }

    // Panel Border
    if (config.panelBorderWidth->value() > 0) {
        // Border box
        CBox borderBox = {widgetBox.x, owner->m_position.y + (config.onBottom->value() * owner->m_transformedSize.y) + (config.panelHeight->value() + config.reservedArea->value() - curYOffset->value() * owner->m_scale) * bottomInvert, owner->m_transformedSize.x, static_cast<double>(config.panelBorderWidth->value())};
        borderBox.y -= owner->m_position.y;

        renderRect(borderBox, config.panelBorderColor->value());
    }


    // unscaled and relative to owner
    //CBox damageBox = {0, (Config::onBottom * (owner->m_transformedSize.y - ((Config::panelHeight + Config::reservedArea)))) - (bottomInvert * curYOffset->value()), owner->m_transformedSize.x, (Config::panelHeight + Config::reservedArea) * owner->m_scale};

    //owner->addDamage(damageBox);
    g_pHyprRenderer->damageMonitor(owner);

    // damage the entire monitor to ensure full redraw during overview
    g_pHyprRenderer->damageMonitor(owner);

    // the list of workspaces to show
    std::vector<SOverviewWorkspace> workspaces;

    if (config.showSpecialWorkspace->value())
        workspaces.push_back({.special = true});

    // find the lowest and highest numbered id to determine which empty workspaces to insert
    int lowestID = INT_MAX;
    int highestID = 1;
    for (auto& ws : State::workspaceState()->workspaces()) {
        if (!ws || !ws->m_monitor || ws->m_monitor->m_id != ownerID)
            continue;
        const auto id = ws->numberedID();
        if (!id || *id < 1)
            continue;
        workspaces.push_back({.special = false, .numbered = *id});
        if (highestID < static_cast<int>(*id)) highestID = static_cast<int>(*id);
        if (lowestID > static_cast<int>(*id)) lowestID = static_cast<int>(*id);
    }

    // include empty workspaces that are between non-empty ones
    if (config.showEmptyWorkspace->value()) {
        int wsIDStart = 1;
        int wsIDEnd = highestID;

        // hyprsplit/split-monitor-workspaces compatibility
        if (numWorkspaces > 0) {
            wsIDStart = std::min<int>(numWorkspaces * ownerID + 1, lowestID);
            wsIDEnd = std::max<int>(numWorkspaces * ownerID + 1, highestID); // always show the initial workspace for current monitor
        }

        for (int i = wsIDStart; i <= wsIDEnd; i++) {
            if (findNumberedWorkspace(static_cast<Workspace::WorkspaceIDContainer>(i)) == nullptr)
                workspaces.push_back({.special = false, .numbered = static_cast<Workspace::WorkspaceIDContainer>(i)});
        }
    }

    // add a new empty workspace at last
    if (config.showNewWorkspace->value()) {
        while (findNumberedWorkspace(static_cast<Workspace::WorkspaceIDContainer>(highestID)) != nullptr)
            highestID++;
        workspaces.push_back({.special = false, .numbered = static_cast<Workspace::WorkspaceIDContainer>(highestID)});
    }

    std::sort(workspaces.begin(), workspaces.end(), [](const SOverviewWorkspace& a, const SOverviewWorkspace& b) {
        if (a.special != b.special)
            return a.special;
        return a.numbered < b.numbered;
    });

    // render workspace boxes
    int wsCount = workspaces.size();
    double monitorSizeScaleFactor = ((config.panelHeight->value() - 2 * config.workspaceMargin->value() - WS_LABEL_HEIGHT) / (owner->m_transformedSize.y)) * owner->m_scale; // scale box with panel height
    double workspaceBoxW = owner->m_transformedSize.x * monitorSizeScaleFactor;
    double workspaceBoxH = owner->m_transformedSize.y * monitorSizeScaleFactor;
    double workspaceGroupWidth = workspaceBoxW * wsCount + (config.workspaceMargin->value() * owner->m_scale) * (wsCount - 1);
    double curWorkspaceRectOffsetX = config.centerAligned->value() ? workspaceScrollOffset->value() + (widgetBox.w / 2.) - (workspaceGroupWidth / 2.) : workspaceScrollOffset->value() + config.workspaceMargin->value();
    double curWorkspaceRectOffsetY = !config.onBottom->value() ? (((config.reservedArea->value() + config.workspaceMargin->value() + WS_LABEL_HEIGHT) * owner->m_scale) - curYOffset->value()) : (owner->m_transformedSize.y - ((config.reservedArea->value() + config.workspaceMargin->value()) * owner->m_scale) - workspaceBoxH + curYOffset->value());
    double workspaceOverflowSize = std::max<double>(((workspaceGroupWidth - widgetBox.w) / 2) + (config.workspaceMargin->value() * owner->m_scale), 0);

    *workspaceScrollOffset = std::clamp<double>(workspaceScrollOffset->goal(), -workspaceOverflowSize, workspaceOverflowSize);

    if (!(workspaceBoxW > 0 && workspaceBoxH > 0)) return;
    for (const auto& tile : workspaces) {
        const auto ws = tile.special ? findDefaultSpecialWorkspace() : findNumberedWorkspace(tile.numbered);
        const bool activeTile = tile.special ? (ws && ws == owner->m_activeSpecialWorkspace) : (ws == owner->m_activeWorkspace);
        // slot = the full-size cell; the focused card fills it, others are shrunk inside it (no overlap)
        const CBox slotBox = {curWorkspaceRectOffsetX, curWorkspaceRectOffsetY, workspaceBoxW, workspaceBoxH};
        const double tileScale  = activeTile ? 1.0 : ANGLED_INACTIVE_SCALE;
        const double tileFactor = monitorSizeScaleFactor * tileScale;
        CBox curWorkspaceBox = {slotBox.x + slotBox.w * (1.0 - tileScale) / 2.0, slotBox.y + slotBox.h * (1.0 - tileScale) / 2.0, slotBox.w * tileScale, slotBox.h * tileScale};
        const double skew = std::round(curWorkspaceBox.h * ANGLED_SKEW_RATIO);
        const auto strips = angledStrips(curWorkspaceBox, skew);

        // workspace number (or name) label above the slot, all on one row
        {
            std::string label = tile.special ? "Special" : std::to_string(tile.numbered);
            if (ws && !tile.special && !ws->displayName().empty()) label = ws->displayName();
            renderWorkspaceLabel(label, activeTile, slotBox, owner->m_scale, monitorClip);
        }

        // card background, clipped to the parallelogram
        const CHyprColor bgColor = activeTile ? CHyprColor(config.workspaceActiveBackground->value()) : CHyprColor(config.workspaceInactiveBackground->value());
        for (const auto& st : strips) {
            if (!config.disableBlur->value()) renderRectWithBlur(st, bgColor);
            else renderRect(st, bgColor);
        }

        auto drawContent = [&](const CBox& clip) {
        // background and bottom layers
        if (!config.hideBackgroundLayers->value()) {
            for (auto& ls : owner->m_layerSurfaceLayers[0]) {
                CBox layerBox = {curWorkspaceBox.pos() + (ls->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT) - owner->m_position) * (tileFactor * owner->m_scale), ls->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT) * (tileFactor * owner->m_scale)};
                renderLayerStub(ls.lock(), owner, layerBox, clip, time);
            }
            for (auto& ls : owner->m_layerSurfaceLayers[1]) {
                CBox layerBox = {curWorkspaceBox.pos() + (ls->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT) - owner->m_position) * (tileFactor * owner->m_scale), ls->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT) * (tileFactor * owner->m_scale)};
                renderLayerStub(ls.lock(), owner, layerBox, clip, time);
            }
        }

        // the mini panel to cover the awkward empty space reserved by the panel
        if (owner->m_activeWorkspace == ws && config.affectStrut->value()) {
            CBox miniPanelBox = {curWorkspaceBox.x, curWorkspaceBox.y, widgetBox.w * tileFactor, widgetBox.h * tileFactor};
            if (config.onBottom->value()) miniPanelBox = {curWorkspaceBox.x, curWorkspaceBox.y + workspaceBoxH - widgetBox.h * tileFactor, widgetBox.w * tileFactor, widgetBox.h * tileFactor};

            if (!config.disableBlur->value()) {
                renderRectWithBlur(miniPanelBox, CHyprColor(0, 0, 0, 0));
            }
            else {
                // what
                renderRect(miniPanelBox, CHyprColor(0, 0, 0, 0));
            }

        }

        if (ws != nullptr) {
            // draw tiled windows
            for (auto& w : Desktop::windowState()->windows()) {
                if (!w) continue;
                if (w->m_workspace == ws && !w->isFloating()) {
                    double wX = curWorkspaceBox.x + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x - owner->m_position.x) * tileFactor * owner->m_scale);
                    double wY = curWorkspaceBox.y + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y - owner->m_position.y) * tileFactor * owner->m_scale);
                    double wW = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x * tileFactor * owner->m_scale;
                    double wH = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y * tileFactor * owner->m_scale;
                    if (!(wW > 0 && wH > 0)) continue;
                    CBox curWindowBox = {wX, wY, wW, wH};
                    //g_pHyprOpenGL->renderRectWithBlur(&curWindowBox, CHyprColor(0, 0, 0, 0));
                    renderWindowStub(w, owner, owner->m_activeWorkspace, curWindowBox, clip, time);
                }
            }
            // draw floating windows
            for (auto& w : Desktop::windowState()->windows()) {
                if (!w) continue;
                if (w->m_workspace == ws && w->isFloating() && ws->getLastFocusedWindow() != w) {
                    double wX = curWorkspaceBox.x + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x - owner->m_position.x) * tileFactor * owner->m_scale);
                    double wY = curWorkspaceBox.y + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y - owner->m_position.y) * tileFactor * owner->m_scale);
                    double wW = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x * tileFactor * owner->m_scale;
                    double wH = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y * tileFactor * owner->m_scale;
                    if (!(wW > 0 && wH > 0)) continue;
                    CBox curWindowBox = {wX, wY, wW, wH};
                    //g_pHyprOpenGL->renderRectWithBlur(&curWindowBox, CHyprColor(0, 0, 0, 0));
                    renderWindowStub(w, owner, owner->m_activeWorkspace, curWindowBox, clip, time);
                }
            }
            // draw last focused floating window on top
            if (ws->getLastFocusedWindow())
                if (ws->getLastFocusedWindow()->isFloating()) {
                    const auto w = ws->getLastFocusedWindow();
                    double wX = curWorkspaceBox.x + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x - owner->m_position.x) * tileFactor * owner->m_scale);
                    double wY = curWorkspaceBox.y + ((w->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y - owner->m_position.y) * tileFactor * owner->m_scale);
                    double wW = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).x * tileFactor * owner->m_scale;
                    double wH = w->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT).y * tileFactor * owner->m_scale;
                    if (wW > 0 && wH > 0) {
                    CBox curWindowBox = {wX, wY, wW, wH};
                    //g_pHyprOpenGL->renderRectWithBlur(&curWindowBox, CHyprColor(0, 0, 0, 0));
                    renderWindowStub(w, owner, owner->m_activeWorkspace, curWindowBox, clip, time); }
                }
        }

        if (owner->m_activeWorkspace != ws || !config.hideRealLayers->value()) {
            // this layer is hidden for real workspace when panel is displayed
            if (!config.hideTopLayers->value())
                for (auto& ls : owner->m_layerSurfaceLayers[2]) {
                    CBox layerBox = {curWorkspaceBox.pos() + (ls->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT) - owner->m_position) * (tileFactor * owner->m_scale), ls->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT) * (tileFactor * owner->m_scale)};
                    renderLayerStub(ls.lock(), owner, layerBox, clip, time);
                }

            if (!config.hideOverlayLayers->value())
                for (auto& ls : owner->m_layerSurfaceLayers[3]) {
                    CBox layerBox = {curWorkspaceBox.pos() + (ls->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT) - owner->m_position) * (tileFactor * owner->m_scale), ls->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT) * (tileFactor * owner->m_scale)};
                    renderLayerStub(ls.lock(), owner, layerBox, clip, time);
                }
        }


        };

        if (!(activeTile && !config.drawActiveWorkspace->value()))
            for (const auto& st : strips)
                drawContent(st);

        if (!activeTile)
            for (const auto& st : strips)
                renderRect(st, CHyprColor(0, 0, 0, ANGLED_INACTIVE_DIM));

        if (activeTile)
            renderAngledBorder(strips, curWorkspaceBox, skew, std::round(3 * owner->m_scale), hyprActiveBorderColor());
        else
            renderAngledBorder(strips, curWorkspaceBox, skew, std::max<double>(1.0, std::round(1 * owner->m_scale)), CHyprColor(1, 1, 1, 0.28));

        // hit-testing uses the whole slot, so clicking anywhere in the card's area selects it
        curWorkspaceBox = slotBox;

        // Resets workspaceBox to scaled absolute coordinates for input detection.
        // While rendering is done in pixel coordinates, input detection is done in
        // scaled coordinates, taking into account monitor scaling.
        // Since the monitor position is already given in scaled coordinates,
        // we only have to scale all relative coordinates, then add them to the
        // monitor position to get a scaled absolute position.
        curWorkspaceBox.scale(1 / owner->m_scale);

        curWorkspaceBox.x += owner->m_position.x;
        curWorkspaceBox.y += owner->m_position.y;
        workspaceBoxes.emplace_back(std::make_tuple(tile, curWorkspaceBox));

        // set the current position to the next workspace box
        curWorkspaceRectOffsetX += workspaceBoxW + config.workspaceMargin->value() * owner->m_scale;
    }

    overviewContext().m_data.clipBox = monitorClip;
}
