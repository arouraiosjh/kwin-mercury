/*
    SPDX-FileCopyrightText: 2026 Giannis
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "mercury.h"
#include "mercury_shader.h"

#include "effect/effecthandler.h"
#include "opengl/glshader.h"
#include "opengl/glshadermanager.h"

#include <KConfigGroup>

#include <QLoggingCategory>
#include <QRandomGenerator>
#include <QVector2D>

#include <algorithm>
#include <cmath>
#include <limits>


Q_LOGGING_CATEGORY(KWIN_MERCURY, "kwin_effect_mercury", QtWarningMsg)

namespace KWin
{

namespace
{
constexpr int s_meshColumns = 32;
constexpr int s_meshRows = 32;

qreal smoothStep(qreal edge0, qreal edge1, qreal x)
{
    const qreal t = std::clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

struct DropState
{
    QPointF center;
    qreal radius;
};

struct MeltState
{
    qreal melt;
    qreal merge;
    qreal neck;
};

MeltState meltState(qreal progress)
{
    return {smoothStep(0.0, 0.45, progress),
            smoothStep(0.15, 0.70, progress),
            smoothStep(0.15, 0.45, progress) * (1.0 - smoothStep(0.45, 0.75, progress))};
}

// Where the bead is and how big it is: it hangs under the window first, then it
// detaches and falls into the icon while surface tension shrinks it.
DropState dropState(const QRectF &rect, const QPointF &icon, qreal progress, qreal stretch, qreal size)
{
    const qreal fall = smoothStep(0.35, 1.0, progress);
    const QPointF hang(rect.center().x(), rect.bottom() - rect.height() * 0.10);
    const QPointF center = hang + (icon - hang) * fall * stretch;

    // The bead wobbles while it forms, the way a real drop does before it lets go.
    const qreal wobble = 1.0 + 0.08 * std::sin(progress * 11.0) * (1.0 - fall);
    const qreal radius = std::min(rect.width(), rect.height()) * size * (1.0 - 0.78 * fall) * wobble;

    return {center, std::max(radius, 2.0)};
}

// Melts the window into a bead: the slab sags, folds onto a wobbling disc and the
// disc then travels into the icon.
void buildDroplet(const QRectF &rect, const QPointF &icon, qreal progress, qreal stretch, qreal size, WindowQuadList &quads)
{
    quads.clear();

    const QPointF center = rect.center();
    const qreal halfW = rect.width() * 0.5;
    const qreal halfH = rect.height() * 0.5;

    const DropState drop = dropState(rect, icon, progress, stretch, size);
    // melt/merge/neck mirror the shader, which rebuilds this mapping to shade the
    // bead as a sphere; keep the two in step.
    const MeltState ms = meltState(progress);
    const qreal melt = ms.melt;
    const qreal merge = ms.merge;
    const qreal neck = ms.neck;

    auto deform = [&](qreal u, qreal v) {
        const QPointF source = rect.topLeft() + QPointF(u * rect.width(), v * rect.height());
        const qreal nx = halfW > 0.0 ? (source.x() - center.x()) / halfW : 0.0;
        const qreal ny = halfH > 0.0 ? (source.y() - center.y()) / halfH : 0.0;

        // Melt: the slab sags under its own weight, the top edge dropping much
        // faster than the bottom one, and bulges sideways.
        const QPointF melted(center.x() + nx * halfW * (1.0 + 0.35 * melt * (1.0 - std::abs(ny))),
                             rect.bottom() - (rect.bottom() - source.y()) * (1.0 - 0.30 * melt));

        // Bead: the whole window is folded onto a wobbling disc. The square is
        // mapped radially onto the circle, so the bead is round and not a box.
        const qreal angle = std::atan2(ny, nx);
        const qreal wobble = 1.0 + 0.12 * std::sin(angle * 3.0 + progress * 12.0);
        // Shirley-Chiu square to disc mapping: the border of the window becomes the
        // border of the bead, so the bead is round and the interior is not folded.
        const qreal fx = nx * std::sqrt(1.0 - ny * ny * 0.5);
        const qreal fy = ny * std::sqrt(1.0 - nx * nx * 0.5);
        QPointF bead = drop.center + QPointF(fx * drop.radius * wobble, fy * drop.radius * wobble);

        // Teardrop: while the bead is still attached it stretches vertically, which
        // is what a drop does just before it lets go.
        bead.ry() = drop.center.y() + (bead.y() - drop.center.y()) * (1.0 + 0.65 * neck);

        return melted + (bead - melted) * merge;
    };

    for (int row = 0; row < s_meshRows; ++row) {
        const qreal v0 = qreal(row) / s_meshRows;
        const qreal v1 = qreal(row + 1) / s_meshRows;
        for (int column = 0; column < s_meshColumns; ++column) {
            const qreal u0 = qreal(column) / s_meshColumns;
            const qreal u1 = qreal(column + 1) / s_meshColumns;

            WindowQuad quad;
            quad[0] = WindowVertex(deform(u0, v0), QPointF(u0, v0));
            quad[1] = WindowVertex(deform(u1, v0), QPointF(u1, v0));
            quad[2] = WindowVertex(deform(u1, v1), QPointF(u1, v1));
            quad[3] = WindowVertex(deform(u0, v1), QPointF(u0, v1));
            quads.append(quad);
        }
    }
}
} // namespace

QPointF MercuryEffect::targetPoint(EffectWindow *window) const
{
    const QRectF icon = window->iconGeometry();
    if (icon.isValid() && !icon.isEmpty()) {
        // Aim just above the icon rather than at its centre.
        return QPointF(icon.center().x(), icon.top() - icon.height() * 0.35);
    }

    // Not every task manager publishes the icon geometry. Fall back to the panel
    // closest to the window, then to the bottom of the work area.
    const QRectF frame = window->frameGeometry();
    const QPointF center = frame.center();
    qreal closest = std::numeric_limits<qreal>::max();
    QPointF target;

    const auto windows = effects->stackingOrder();
    for (EffectWindow *candidate : windows) {
        if (!candidate->isDock() || candidate->isMinimized()) {
            continue;
        }
        const QRectF dock = candidate->frameGeometry();
        if (dock.isEmpty()) {
            continue;
        }
        const QPointF nearest(std::clamp(center.x(), dock.left(), dock.right()),
                              std::clamp(center.y(), dock.top(), dock.bottom()));
        const qreal distance = QLineF(center, nearest).length();
        if (distance < closest) {
            closest = distance;
            const qreal lift = dock.width() > dock.height() ? dock.height() * 0.5 : 0.0;
            target = QPointF(nearest.x(), nearest.y() - lift);
        }
    }

    if (closest < std::numeric_limits<qreal>::max()) {
        return target;
    }

    const QRectF area = effects->clientArea(WorkArea, window);
    return QPointF(center.x(), area.bottom() - 24.0);
}

MercuryEffect::MercuryEffect()
{
    qCWarning(KWIN_MERCURY) << "kwin-effect-mercury" << MERCURY_VERSION << "loaded";
    initShader();
    reconfigure(ReconfigureAll);

    connect(effects, &EffectsHandler::windowAdded, this, &MercuryEffect::slotWindowAdded);
    connect(effects, &EffectsHandler::windowDeleted, this, &MercuryEffect::slotWindowDeleted);

    const auto windows = effects->stackingOrder();
    for (EffectWindow *window : windows) {
        slotWindowAdded(window);
    }

    setVertexSnappingMode(RenderGeometry::VertexSnappingMode::None);
}

MercuryEffect::~MercuryEffect() = default;

bool MercuryEffect::supported()
{
    return OffscreenEffect::supported() && effects->animationsSupported();
}

void MercuryEffect::initShader()
{
    auto shader = ShaderManager::instance()->generateCustomShader(
        ShaderTrait::MapTexture | ShaderTrait::Modulate | ShaderTrait::AdjustSaturation | ShaderTrait::TransformColorspace,
        QByteArray(),
        s_mercuryFragmentShader);

    bool valid = shader != nullptr;
#if !defined(MERCURY_KWIN_6_7_API)
    // KWin < 6.7 returns a shader object even when compilation failed.
    valid = valid && shader->isValid();
#endif
    if (!valid) {
        qCWarning(KWIN_MERCURY) << "Failed to compile the mercury shader, falling back to a plain fade";
        m_shader.reset();
        return;
    }

    m_shader = std::move(shader);
}

void MercuryEffect::reconfigure(ReconfigureFlags)
{
    const KConfigGroup config = effects->config()->group(QStringLiteral("Effect-mercury"));

    m_duration = std::chrono::milliseconds(std::clamp(config.readEntry(QStringLiteral("Duration"), 520), 1, 10000));
    m_stretch = std::clamp(config.readEntry(QStringLiteral("Stretch"), 1.0), 0.0, 1.0);
    m_shine = std::clamp(config.readEntry(QStringLiteral("Shine"), 0.9), 0.0, 3.0);
    m_size = std::clamp(config.readEntry(QStringLiteral("BeadSize"), 0.55), 0.05, 1.0);
}

bool MercuryEffect::isAnimatedWindow(EffectWindow *window) const
{
    if (window->isPopupWindow() || window->isOutline() || window->isLockScreen()) {
        return false;
    }
    if (window->isDesktop() || window->isDock() || window->isToolbar() || window->isMenu()) {
        return false;
    }
    if (window->isNotification() || window->isTooltip() || window->isSplash() || window->isOnScreenDisplay()) {
        return false;
    }
    if (window->isComboBox() || window->isDropdownMenu() || window->isPopupMenu() || window->isSpecialWindow()) {
        return false;
    }
    if (window->isX11Client() && !window->isManaged()) {
        return false;
    }
    return true;
}

void MercuryEffect::slotWindowAdded(EffectWindow *window)
{
    connect(window, &EffectWindow::minimizedChanged, this, [this, window]() {
        slotMinimizedChanged(window);
    });
}

void MercuryEffect::slotWindowDeleted(EffectWindow *window)
{
    m_animations.remove(window);
}

void MercuryEffect::slotMinimizedChanged(EffectWindow *window)
{
    if (effects->activeFullScreenEffect()) {
        return;
    }
    if (!isAnimatedWindow(window)) {
        return;
    }

    startAnimation(window);
}

void MercuryEffect::startAnimation(EffectWindow *window)
{
    MercuryAnimation &animation = m_animations[window];

    if (animation.timeLine.running()) {
        animation.timeLine.toggleDirection();
    } else {
        animation.timeLine.reset();
#if defined(MERCURY_KWIN_6_7_API)
        animation.timeLine.setDuration(animationTime(m_duration));
#else
        animation.timeLine.setDuration(std::chrono::milliseconds(static_cast<int>(animationTime(m_duration))));
#endif
        // A liquid does not fall linearly: it hangs, lets go and then drops.
        animation.timeLine.setEasingCurve(QEasingCurve::InOutQuad);
        animation.timeLine.setDirection(window->isMinimized() ? TimeLine::Forward : TimeLine::Backward);
        animation.visibleRef = EffectWindowVisibleRef(window, EffectWindow::PAINT_DISABLED_BY_MINIMIZE);
        animation.seed = QPointF(QRandomGenerator::global()->generateDouble(),
                                 QRandomGenerator::global()->generateDouble());

        // Coordinates are relative to the frame's top-left corner, which is the
        // space the offscreen quads use.
        const QRectF frame = window->frameGeometry();
        const QPointF target = targetPoint(window);
        animation.center = target - frame.topLeft();

        qCWarning(KWIN_MERCURY) << "mercury:" << window->caption()
                                << "icon" << window->iconGeometry()
                                << "target" << target
                                << "frame" << frame;
    }

    redirect(window);
    effects->addRepaintFull();
}

#if defined(MERCURY_KWIN_6_7_API)
void MercuryEffect::prePaintScreen(ScreenPrePaintData &data)
{
    if (!m_animations.isEmpty()) {
        data.mask |= PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS;
    }
    effects->prePaintScreen(data);
}

void MercuryEffect::prePaintWindow(RenderView *view, EffectWindow *window, WindowPrePaintData &data)
{
    auto it = m_animations.find(window);
    if (it != m_animations.end()) {
        it->timeLine.advance(view);
        data.setTransformed();
    }

    effects->prePaintWindow(view, window, data);
}
#else
void MercuryEffect::prePaintScreen(ScreenPrePaintData &data, std::chrono::milliseconds presentTime)
{
    if (!m_animations.isEmpty()) {
        data.mask |= PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS;
    }
    effects->prePaintScreen(data, presentTime);
}

void MercuryEffect::prePaintWindow(EffectWindow *window, WindowPrePaintData &data, std::chrono::milliseconds presentTime)
{
    auto it = m_animations.find(window);
    if (it != m_animations.end()) {
        it->timeLine.advance(presentTime);
        data.setTransformed();
    }

    effects->prePaintWindow(window, data, presentTime);
}
#endif

void MercuryEffect::apply(EffectWindow *window, int mask, WindowPaintData &data, WindowQuadList &quads)
{
    Q_UNUSED(mask)

    auto it = m_animations.constFind(window);
    if (it == m_animations.constEnd()) {
        return;
    }

    const qreal progress = it->timeLine.value();
    const QRectF frame = window->frameGeometry();
    const QRectF expanded = window->expandedGeometry();

    // OffscreenEffect hands us quads relative to the frame's top-left corner.
    const QRectF rect(expanded.topLeft() - frame.topLeft(), expanded.size());
    const DropState drop = dropState(rect, it->center, progress, m_stretch, m_size);
    const MeltState melt = meltState(progress);
    buildDroplet(rect, it->center, progress, m_stretch, m_size, quads);

    if (!m_shader) {
        data.multiplyOpacity(1.0 - progress);
        return;
    }

    setShader(window, m_shader.get());

    ShaderBinder binder(m_shader.get());
    m_shader->setUniform("u_resolution", QVector2D(expanded.width(), expanded.height()));
    m_shader->setUniform("u_progress", float(progress));
    m_shader->setUniform("u_seed", QVector2D(it->seed));
    m_shader->setUniform("u_dropCenter", QVector2D(drop.center));
    m_shader->setUniform("u_dropRadius", float(drop.radius));
    m_shader->setUniform("u_shine", float(m_shine));
    m_shader->setUniform("u_rectSize", QVector2D(rect.width(), rect.height()));
    m_shader->setUniform("u_melt", float(melt.melt));
    m_shader->setUniform("u_merge", float(melt.merge));
    m_shader->setUniform("u_neck", float(melt.neck));
}

void MercuryEffect::postPaintScreen()
{
    for (auto it = m_animations.begin(); it != m_animations.end();) {
        if (it->timeLine.done()) {
            unredirect(it.key());
            it = m_animations.erase(it);
        } else {
            ++it;
        }
    }

    if (!m_animations.isEmpty()) {
        effects->addRepaintFull();
    }

    effects->postPaintScreen();
}

bool MercuryEffect::isActive() const
{
    return !m_animations.isEmpty();
}

} // namespace KWin
