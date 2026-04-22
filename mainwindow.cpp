#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <functional>
#include <QAction>
#include <QBrush>
#include <QFontMetrics>
#include <QGradient>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QMenu>
#include <QEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QProxyStyle>
#include <QSize>
#include <QStyle>
#include <QStyleOptionMenuItem>
#include <QWidgetAction>

class MenuLargeIconProxyStyle : public QProxyStyle
{
public:
    explicit MenuLargeIconProxyStyle(const QSize &iconSize, QStyle *baseStyle = nullptr)
        : QProxyStyle(baseStyle), m_iconSize(iconSize)
    {
    }

    int pixelMetric(PixelMetric metric, const QStyleOption *option = nullptr, const QWidget *widget = nullptr) const override
    {
        // QMenu uses PM_SmallIconSize to size the icon rectangle in menu items.
        // It's a single int, so we pick the max dimension (menus use a square icon rect).
        if (metric == QStyle::PM_SmallIconSize)
            return qMax(m_iconSize.width(), m_iconSize.height());
        return QProxyStyle::pixelMetric(metric, option, widget);
    }

private:
    QSize m_iconSize;
};

class ThumbnailMenuRowWidget : public QWidget
{
public:
    explicit ThumbnailMenuRowWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_Hover, true);
        setMouseTracking(true);
    }

    void setOnClick(std::function<void()> onClick)
    {
        m_onClick = std::move(onClick);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);

        if (!m_hovered)
            return;

        // Let the current style paint the same selected-menu-item background
        // that normal QMenu actions get, so colors/gradients match.
        QPainter p(this);
        QStyleOptionMenuItem opt;
        opt.initFrom(this);
        opt.rect = rect();
        opt.state |= QStyle::State_Selected | QStyle::State_Enabled;
        opt.checkType = QStyleOptionMenuItem::NotCheckable;
        opt.menuItemType = QStyleOptionMenuItem::Normal;
        opt.text = QString();
        opt.icon = QIcon();
        opt.maxIconWidth = 0;

        // Use the menu's palette if we're embedded in a menu.
        QMenu *menu = qobject_cast<QMenu *>(parentWidget());
        if (menu)
            opt.palette = menu->palette();

        // CE_MenuItem is supported in Qt 6; it draws the same selection background as real items.
        style()->drawControl(QStyle::CE_MenuItem, &opt, &p, menu ? static_cast<QWidget *>(menu) : this);
    }

    void enterEvent(QEnterEvent *event) override
    {
        QWidget::enterEvent(event);
        m_hovered = true;
        update();
    }

    void leaveEvent(QEvent *event) override
    {
        QWidget::leaveEvent(event);
        m_hovered = false;
        update();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        QWidget::mouseReleaseEvent(event);
        if (event->button() != Qt::LeftButton)
            return;

        if (rect().contains(event->position().toPoint()) && m_onClick)
            m_onClick();
    }

private:
    bool m_hovered = false;
    std::function<void()> m_onClick;
};

static QPixmap makeDemoThumbnail(const QSize &size, const QString &title)
{
    QPixmap pm(size);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QRect r = pm.rect().adjusted(1, 1, -2, -2);
    QLinearGradient g(r.topLeft(), r.bottomRight());
    g.setColorAt(0.0, QColor(40, 140, 255));
    g.setColorAt(1.0, QColor(120, 50, 220));
    p.setBrush(g);
    p.setPen(QPen(QColor(255, 255, 255, 60), 1));
    p.drawRoundedRect(r, 10, 10);

    QFont f = p.font();
    f.setBold(true);
    f.setPointSizeF(qMax(9.0, f.pointSizeF()));
    p.setFont(f);
    p.setPen(Qt::white);

    const QString text = title.isEmpty() ? QStringLiteral("Thumbnail") : title;
    p.drawText(r.adjusted(10, 10, -10, -10), Qt::AlignLeft | Qt::AlignTop, text);
    p.end();

    return pm;
}

static QWidgetAction *makeRightThumbnailMenuRow(QMenu *menu, const QString &text, const QPixmap &thumb)
{
    auto *rowAction = new QWidgetAction(menu);
    rowAction->setText(text);

    auto *row = new ThumbnailMenuRowWidget(menu);
    row->setObjectName(QStringLiteral("thumbnailMenuRow"));
    row->setOnClick([menu, rowAction]() {
        rowAction->trigger();
        menu->close();
    });

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(10, 6, 10, 6);
    layout->setSpacing(12);

    auto *textLabel = new QLabel(text, row);
    textLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto *thumbLabel = new QLabel(row);
    thumbLabel->setPixmap(thumb);
    thumbLabel->setFixedSize(thumb.size());
    thumbLabel->setScaledContents(false);

    layout->addWidget(textLabel);
    layout->addWidget(thumbLabel);

    rowAction->setDefaultWidget(row);
    return rowAction;
}

static QPixmap loadThumbnailOrFallback(const QSize &targetSize)
{
    QPixmap pm(QStringLiteral(":/Thumbnails/bar-chart.bmp"));
    if (pm.isNull())
        pm.load(QStringLiteral("bar-chart.bmp")); // fallback if resources aren't built yet

    if (pm.isNull())
        return makeDemoThumbnail(targetSize, QStringLiteral("Missing"));

    return pm.scaled(targetSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    auto *thumbMenu = ui->menubar->addMenu(tr("&Thumbnails"));

    // Option A (simple): big icon on the left.
    const QSize iconSize(90, 120);
    thumbMenu->setStyle(new MenuLargeIconProxyStyle(iconSize, thumbMenu->style()));

    const QPixmap leftThumb = loadThumbnailOrFallback(iconSize);
    auto *leftAction = thumbMenu->addAction(QIcon(leftThumb), tr("&Ancestor Chart (big left icon)"));
    leftAction->setToolTip(tr("This is a normal QAction with a large icon.\nA QProxyStyle overrides the menu icon metric."));
    connect(leftAction, &QAction::triggered, this, [this]() {
        QMessageBox::information(this, tr("Clicked"), tr("Clicked: Ancestor Chart (big left icon)"));
    });

    thumbMenu->addSeparator();

    // Option B (custom row): text on the left + big thumbnail on the right.
    const QPixmap rightThumb = loadThumbnailOrFallback(QSize(90, 120));
    auto *rightRow = makeRightThumbnailMenuRow(thumbMenu, tr("&Ancestor Chart"), rightThumb);
    thumbMenu->addAction(rightRow);
    connect(rightRow, &QAction::triggered, this, [this]() {
        QMessageBox::information(this, tr("Clicked"), tr("Clicked: Ancestor Chart (right thumbnail row)"));
    });

    thumbMenu->addSeparator();
    auto *normalAction = thumbMenu->addAction(tr("Normal item (no thumbnail)"));
    connect(normalAction, &QAction::triggered, this, [this]() {
        QMessageBox::information(this, tr("Clicked"), tr("Clicked: Normal item (no thumbnail)"));
    });
}

MainWindow::~MainWindow()
{
    delete ui;
}
