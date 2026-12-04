#include "fin_float.h"
#include "ui_fin_float.h"
#include <QApplication>
#include <QScreen>
#include <QStyle>
#include <cmath>

//自定义全局快捷键ID
#define HOTKEY_ID_TOGGLE            1002

//部分MinGW头文件在_WIN32_WINNT较低时未提供该宏,此处兜底
#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT                0x4000
#endif

/**
  * @brief 判断悬浮窗能否完整显示在任一屏幕的可用区域内
  * @param pos:窗口左上角坐标
  * @param size:窗口尺寸
  * @return 能完整显示返回true
  */
static bool is_window_fully_visible(const QPoint &pos,const QSize &size)
{
    //要求整个窗口矩形都被屏幕可用区域包含,避免窗口部分超出边缘导致显示不全
    //换显示器或拔掉外接屏后旧坐标无法完整显示时,回退到默认位置
    QRect window_rect(pos,size);
    for (QScreen *screen : QGuiApplication::screens())
    {
        if (screen && screen->availableGeometry().contains(window_rect))
        {
            return true;
        }
    }
    return false;
}

/**
  * @brief 获取虚拟桌面区域(所有显示器几何的并集)
  * @return 虚拟桌面矩形,无屏幕时返回空矩形
  */
static QRect virtual_desktop_geometry()
{
    QRect rect;
    for (QScreen *screen : QGuiApplication::screens())
    {
        if (screen)
        {
            rect = rect.united(screen->geometry());
        }
    }
    return rect;
}

/**
  * @brief 获取窗口所在的显示器
  * @param window:窗口
  * @return 窗口中心点所在的显示器,无法判断时返回主显示器
  */
static QScreen *window_screen(const QWidget &window)
{
    QScreen *screen = QGuiApplication::screenAt(window.frameGeometry().center());
    if (screen == nullptr)
    {
        screen = QGuiApplication::primaryScreen();
    }
    return screen;
}

/**
  * @brief 把窗口移动到指定显示器的可用区域内居中显示
  * @param window:窗口
  * @param screen:目标显示器
  *
  * 窗口已完整位于目标显示器内时不做移动,保留用户手动摆放的位置
  */
static void move_window_to_screen_center(QWidget &window, QScreen *screen)
{
    if (screen == nullptr)
    {
        return;
    }

    QRect geo = screen->availableGeometry();
    if (geo.contains(window.frameGeometry()))
    {
        return;
    }

    QPoint pos = geo.center() - window.rect().center();
    //窗口尺寸大于显示器可用区域时,保证左上角不越界
    pos.setX(qMax(geo.left(), pos.x()));
    pos.setY(qMax(geo.top(), pos.y()));
    window.move(pos);
}

/**
  * @brief 按比例计算显示块内的y坐标
  * @param ratio:价格比例
  * @param block_height:显示块高度
  * @return 块内y坐标,比例非有限值时返回块中心,并限制在块内
  */
static int32_t calc_block_y(double ratio,int32_t block_height)
{
    double y = 0.0;
    //比例非有限值(除零产生的nan/inf)时退化为块中心
    if(std::isfinite(ratio))
    {
        y = 2 + ratio * (block_height - 5);
    }
    else
    {
        y = block_height / 2.0;
    }
    //限制在块内,避免越界绘制
    return qBound(0,(int32_t)std::lround(y),qMax(0,block_height - 1));
}

/**
  * @brief 构造函数
  * @param parent:父窗口
  * @retval 无
  * 	@arg
 */
FinFloat::FinFloat(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::FinFloat)
{
    ui->setupUi(this);

    //设置窗口标志 工具窗口 无标题栏 顶层显示
    this->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    //背景透明
    this->setAttribute(Qt::WA_TranslucentBackground);

    //开启鼠标追踪,用于悬停显示
    this->setMouseTracking(true);

    //连接设置改变槽
    connect(&m_settings_w,&SettingsWindow::sig_settings_changed,this,&FinFloat::slot_settings_changed);
    //连接刷新槽
    connect(&m_api_poller,&ApiPoller::sig_refresh_info,this,&FinFloat::slot_refresh_info);

    //用设置项初始化ui
    m_settings = m_settings_w.get_settings_pointer();
    init_ui_by_settings();
    //用设置项初始化api
    m_api_poller.set_by_settings(m_settings_w.get_settings_pointer());
    //立即刷新一次
    m_api_poller.slot_timer_timeout();

    //字体同步到自身与悬停提示
    QFont font(m_settings->show.font_family, m_settings->show.font_point_size);
    this->setFont(font);
    QToolTip::setFont(font);

    //注册老板键
    bool hotkey_ok = register_boss_hotkey(m_settings->show.boss_key);

    //初始化系统托盘,作为悬浮窗隐藏后的恢复入口
    init_tray_icon();

    //按设置恢复位置并决定显示或隐藏
    restore_position();
    //老板键与托盘都不可用时强制显示,避免窗口隐藏后无法找回
    bool need_show = (m_settings->show.visible != 0);
    if(!need_show && !hotkey_ok && !m_tray_icon)
    {
        qWarning()<<"no boss key and no system tray, force show float window";
        need_show = true;
    }
    if(need_show)
    {
        this->showNormal();
        this->raise();
        this->activateWindow();
    }
    else
    {
        this->hide();
    }
    update_tray_menu();
}

/**
  * @brief 析构函数
  * @param 无
  * @retval 无
  * 	@arg
 */
FinFloat::~FinFloat()
{
    //注销全局热键,避免退出后热键残留
    UnregisterHotKey((HWND)this->winId(), HOTKEY_ID_TOGGLE);
    //移除托盘图标
    if(m_tray_icon)
    {
        m_tray_icon->hide();
    }
    delete ui;
}

/**
  * @brief 注册老板键全局热键(Alt + 配置按键)
  * @param key:按键字符,仅支持字母与数字
  * @return 是否注册成功,true:成功
  */
bool FinFloat::register_boss_hotkey(char key)
{
    HWND hwnd = (HWND)this->winId();

    //先注销已注册的热键,避免配置变更后旧键位残留
    UnregisterHotKey(hwnd, HOTKEY_ID_TOGGLE);

    //统一大写并校验,仅允许字母与数字键,其余回退默认键
    if(key>='a' && key<='z')
    {
        key = key - 'a' + 'A';
    }
    if(!((key>='A' && key<='Z') || (key>='0' && key<='9')))
    {
        qWarning()<<"invalid boss key:"<<key<<", use default 'E'";
        key = 'E';
    }

    //固定使用Alt作为修饰键,MOD_NOREPEAT避免长按重复触发
    if(!RegisterHotKey(hwnd, HOTKEY_ID_TOGGLE, MOD_ALT | MOD_NOREPEAT, key))
    {
        qWarning()<<"RegisterHotKey failed, key: Alt+"<<key<<" error:"<<GetLastError();
        return false;
    }

    return true;
}

/**
  * @brief 按设置恢复悬浮窗位置
  * @param 无
  * @retval 无
  */
void FinFloat::restore_position(void)
{
    QPoint saved_pos(m_settings->show.pos_x,m_settings->show.pos_y);

    //启用了位置记忆且记录过位置(非0,0)时,恢复到上次的位置
    if(m_settings->show.save_position && (saved_pos.x() != 0 || saved_pos.y() != 0))
    {
        if(is_window_fully_visible(saved_pos,this->size()))
        {
            this->move(saved_pos);
            return;
        }
        //换显示器或分辨率变化后旧坐标无法完整显示,回退默认位置
        qWarning()<<"saved float window can not fully show at:"<<saved_pos<<" size:"<<this->size();
    }

    //默认显示在顶端右侧
    QScreen* screen = QGuiApplication::primaryScreen();
    if(screen)
    {
        QRect geo = screen->availableGeometry();
        int x = (int)(geo.right()*0.77) - this->width();
        this->move(qMax(0,x), 2);
    }
}

/**
  * @brief 退出前记录悬浮窗位置到配置文件
  * @param 无
  * @retval 无
  */
void FinFloat::save_position_on_quit(void)
{
    //未启用位置记忆时不写盘,避免覆盖用户已有的记录
    if(m_settings->show.save_position)
    {
        m_settings_w.save_float_position(this->x(), this->y());
    }
}

/**
  * @brief 初始化系统托盘图标
  * @param 无
  * @retval 无
  */
void FinFloat::init_tray_icon(void)
{
    //系统不支持托盘时直接返回,由调用方兜底显示悬浮窗
    if(!QSystemTrayIcon::isSystemTrayAvailable())
    {
        qWarning()<<"system tray is not available";
        return;
    }

    //优先使用资源图标,资源缺失时用系统图标兜底,保证托盘入口一定存在
    QIcon tray_icon(":/icons/float.png");
    if(tray_icon.isNull())
    {
        tray_icon = this->style()->standardIcon(QStyle::SP_ComputerIcon);
    }

    m_tray_menu = new QMenu(this);
    m_tray_menu->setFont(this->font());

    //显示/隐藏悬浮窗
    m_tray_action_toggle = m_tray_menu->addAction("隐藏悬浮窗");
    connect(m_tray_action_toggle,&QAction::triggered,this,&FinFloat::slot_toggle_visible);
    //打开设置界面
    QAction *settings_action = m_tray_menu->addAction("设置");
    connect(settings_action,&QAction::triggered,this,&FinFloat::show_settings_window);
    m_tray_menu->addSeparator();
    //退出程序
    QAction *quit_action = m_tray_menu->addAction("退出");
    connect(quit_action,&QAction::triggered,qApp,&QApplication::quit);

    //菜单弹出前刷新文字,保证与实际显示状态一致
    connect(m_tray_menu,&QMenu::aboutToShow,this,&FinFloat::update_tray_menu);

    m_tray_icon = new QSystemTrayIcon(tray_icon,this);
    m_tray_icon->setToolTip("fin_float");
    m_tray_icon->setContextMenu(m_tray_menu);
    //单击或双击托盘图标切换显示状态
    connect(m_tray_icon,&QSystemTrayIcon::activated,this,[this](QSystemTrayIcon::ActivationReason reason) {
        if(reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
        {
            slot_toggle_visible();
        }
    });
    m_tray_icon->show();
}

/**
  * @brief 按当前显示状态刷新托盘菜单文字
  * @param 无
  * @retval 无
  */
void FinFloat::update_tray_menu(void)
{
    if(m_tray_action_toggle)
    {
        m_tray_action_toggle->setText(this->isVisible() ? "隐藏悬浮窗" : "显示悬浮窗");
    }
}

/**
  * @brief 显示设置界面
  * @param 无
  * @retval 无
  */
void FinFloat::show_settings_window(void)
{
    //设置界面跟随悬浮窗所在显示器显示,避免悬浮窗拖到副屏后设置界面仍留在主屏
    move_window_to_screen_center(m_settings_w, window_screen(*this));
    m_settings_w.showNormal();
    m_settings_w.raise();
    m_settings_w.activateWindow();
}

/**
  * @brief 显示/隐藏切换
  * @param 无
  * @retval 无
  */
void FinFloat::slot_toggle_visible(void)
{
    if(this->isVisible())
    {
        this->hide();
    }
    else
    {
        this->showNormal();
        this->raise();
        this->activateWindow();
    }
    update_tray_menu();
}

/**
  * @brief 刷新显示槽
  * @param info 待刷新的数据
  * @retval 无
  * 	@arg
 */
void FinFloat::slot_refresh_info(ShowTargetInfo info)
{
//    QMutexLocker locker(&m_data_mutex);

    //计算涨跌幅,昨收为0(停牌/接口空值)时不计算,避免除零得到inf
    info.rate = 0.0;
    if(info.prev_close > 0.0)
    {
        info.rate = (info.current_price - info.prev_close) / info.prev_close * 100.0;
    }

    //找对应代码是第几个显示
    int32_t index = -1;
    for (int32_t i=0,j=0;i<m_settings->target.size();i++)
    {
        if(m_settings->target[i].enabled)
        {
            if(m_settings->target[i].code == info.code)
            {
                //记录显示位置
                index = j;
                break;
            }
            j++;
        }
    }

    //找到后设置对应显示组
    if(index>=0 && index<m_target_infos.size())
    {
        //缓存最新信息
        m_target_infos[index] = info;
        //图表显示
        if(m_settings->show.mode == MODE_GRAPHICAL)
        {
            //清除当前标的显示后重新计算显示
            m_line_group[index].lines.clear();
            //x坐标计算,使用有符号数避免负值下溢
            int32_t x_start=0,x_end=0,x_mid=0;
            //横向
            if(m_settings->show.orientation == ORIENTATION_H)
            {
                x_start = 2 + index*m_settings->show.block_width;
                //块宽过小时下溢保护
                x_end = x_start + qMax(0,m_settings->show.block_width - 5);
            }
            //纵向
            else
            {
                x_start = 2;
                x_end = qMax(x_start,m_settings->show.block_width - 5);
            }
            x_mid = (x_start + x_end)/2;

            //y坐标计算
            //按设置的最小波动范围展开显示,比例下限保护避免除零
            double min_scale_ratio = 1.0 + m_settings->show.min_price_range;
            if(min_scale_ratio <= 1.0)
            {
                min_scale_ratio = 1.01;
            }
            double price_high = (info.today_high>info.prev_close)? info.today_high:info.prev_close;
            double price_low = (info.today_low<info.prev_close)? info.today_low:info.prev_close;
            //最低价为0时不参与最小范围计算,避免除零
            if(price_low > 0.0 && (price_high/price_low)<min_scale_ratio)
            {
                if(info.current_price>=info.prev_close)
                {
                    price_high = price_low*min_scale_ratio;
                }
                else
                {
                    price_low = price_high/min_scale_ratio;
                }
            }
            LineInfo line;
            int32_t y = 0;
            double ratio = 0.0;
            line.line_width = m_settings->show.line_width;
            line.color = m_settings->show.prev_close_color;
            //停牌等异常情况处理,今开无效时也按停牌处理
            if(price_high==price_low || qFuzzyIsNull(info.open))
            {
                y = m_settings->show.block_height/2;
                //纵向处理
                if(m_settings->show.orientation == ORIENTATION_V)
                {
                    y += index*m_settings->show.block_height;
                }
                line.start_point = QPoint(x_start,y);
                line.end_point = QPoint(x_end,y);
                m_line_group[index].lines.push_back(line);
            }
            else
            {
                //昨收显示
                ratio = (price_high - info.prev_close) / (price_high - price_low);
                y = calc_block_y(ratio,m_settings->show.block_height);
                //纵向处理
                if(m_settings->show.orientation == ORIENTATION_V)
                {
                    y += index*m_settings->show.block_height;
                }
                line.start_point = QPoint(x_start,y);
                line.end_point = QPoint(x_end,y);
                m_line_group[index].lines.push_back(line);

                //现价颜色按对比基准判断
                double compare_price = (m_settings->show.compare_base == COMPARE_TO_OPEN) ? info.open : info.prev_close;
                if(info.current_price >= compare_price)
                {
                    line.color = m_settings->show.up_color;
                }
                else
                {
                    line.color = m_settings->show.down_color;
                }
                //今开显示,左半段
                ratio = (price_high - info.open) / (price_high - price_low);
                y = calc_block_y(ratio,m_settings->show.block_height);
                //纵向处理
                if(m_settings->show.orientation == ORIENTATION_V)
                {
                    y += index*m_settings->show.block_height;
                }
                line.start_point = QPoint(x_start,y);
                line.end_point = QPoint(x_mid,y);
                m_line_group[index].lines.push_back(line);
                //现价显示,右半段
                ratio = (price_high - info.current_price) / (price_high - price_low);
                y = calc_block_y(ratio,m_settings->show.block_height);
                //纵向处理
                if(m_settings->show.orientation == ORIENTATION_V)
                {
                    y += index*m_settings->show.block_height;
                }
                line.start_point = QPoint(x_mid,y);
                line.end_point = QPoint(x_end,y);
                m_line_group[index].lines.push_back(line);

                //今日范围显示
                ratio = (price_high - info.today_high) / (price_high - price_low);
                y = calc_block_y(ratio,m_settings->show.block_height);
                //纵向处理
                if(m_settings->show.orientation == ORIENTATION_V)
                {
                    y += index*m_settings->show.block_height;
                }
                line.start_point = QPoint(x_mid,y);
                ratio = (price_high - info.today_low) / (price_high - price_low);
                y = calc_block_y(ratio,m_settings->show.block_height);
                //纵向处理
                if(m_settings->show.orientation == ORIENTATION_V)
                {
                    y += index*m_settings->show.block_height;
                }
                line.end_point = QPoint(x_mid,y);
                m_line_group[index].lines.push_back(line);
            }
        }
        //数字显示此处不处理,直接重绘处理
        else
        {
        }
    }

    update();
}

/**
  * @brief 设置改变槽
  * @param 无
  * @retval 无
  * 	@arg
 */
void FinFloat::slot_settings_changed()
{
    //记录改动前的可见状态,用于判断是否需要重新定位窗口
    bool was_visible = this->isVisible();

    //字体同步到自身与悬停提示
    QFont font(m_settings->show.font_family, m_settings->show.font_point_size);
    this->setFont(font);
    QToolTip::setFont(font);

    //初始化界面后清空显示
    init_ui_by_settings();
    update();
    //同步给api
    m_api_poller.set_by_settings(m_settings_w.get_settings_pointer());
    m_api_poller.slot_timer_timeout();

    //按最新配置重新注册老板键
    bool hotkey_ok = register_boss_hotkey(m_settings->show.boss_key);

    //按设置显示或隐藏悬浮窗
    if(m_settings->show.visible)
    {
        //从隐藏状态恢复时按记录重新定位,已显示时保持当前拖动位置
        if(!was_visible)
        {
            restore_position();
        }
        this->showNormal();
        this->raise();
        this->activateWindow();
    }
    else if(!hotkey_ok && !m_tray_icon)
    {
        //老板键和托盘都不可用时保持显示,避免窗口无法找回
        qWarning()<<"no boss key and no system tray, keep float window visible";
        this->showNormal();
    }
    else
    {
        this->hide();
    }
    update_tray_menu();
}

/**
  * @brief 重写绘制事件
  * @param 无
  * @retval 无
  * 	@arg
 */
void FinFloat::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(0.5, 0.5);
    //背景色近乎透明
    QColor color_backgroud(255, 255, 255, 1);

//    QMutexLocker locker(&m_data_mutex);

    //图表显示
    if(m_settings->show.mode == MODE_GRAPHICAL)
    {
        //绘制整块背景
        painter.fillRect(rect(),color_backgroud);
        for (int32_t i=0; i<m_line_group.size(); i++)
        {
            const LineGroup &group = m_line_group[i];
            for (int32_t j=0; j< group.lines.size();j++)
            {
                const LineInfo &line = group.lines[j];
                //设置画笔:颜色+线宽
                painter.setPen(QPen(line.color, line.line_width));
                //起终点相同画点
                if(line.start_point == line.end_point)
                {
                    painter.save();
                    painter.translate(-0.5, -0.5);
                    painter.drawPoint(line.start_point);
                    painter.restore();
                }
                //不相同画线
                else
                {
                    painter.drawLine(line.start_point, line.end_point);
                }
            }
        }
    }
    //数字显示
    else
    {
        //使用字体
        QFont font(m_settings->show.font_family, m_settings->show.font_point_size);
        painter.setFont(font);
        painter.setPen(m_settings->show.prev_close_color);
        uint32_t x=0,y=0;
        //没有要显示的特殊处理
        if(m_target_infos.size() == 0)
        {
            painter.fillRect(QRect(x,y,m_settings->show.block_width,m_settings->show.block_height),color_backgroud);
            QRect textRect(x, y, m_settings->show.block_width, m_settings->show.block_height);
            painter.drawText(textRect, Qt::AlignCenter, "*");
            return;
        }

        for (int32_t i=0; i<m_target_infos.size(); i++)
        {
            //横向
            if(m_settings->show.orientation == ORIENTATION_H)
            {
                x = i*m_settings->show.block_width;
                y = 0;
            }
            else
            {
                x = 0;
                y = i*m_settings->show.block_height;
            }
            //绘制本区域背景色
            painter.fillRect(QRect(x,y,m_settings->show.block_width,m_settings->show.block_height),color_backgroud);
            QString str_show = QString::number(m_target_infos[i].current_price) + " ";
            if(m_target_infos[i].current_price<0.01)
            {
                str_show = "0 *";
            }
            else
            {
                if(m_target_infos[i].rate>0)
                {
                    str_show = str_show + "+" + QString::number(m_target_infos[i].rate,'f',2) + "%";
                }
                else
                {
                    str_show = str_show + QString::number(m_target_infos[i].rate,'f',2) + "%";
                }
            }
            //绘制文字
            QRect textRect(x, y, m_settings->show.block_width, m_settings->show.block_height);
            painter.drawText(textRect, Qt::AlignCenter, str_show);
        }
    }
}

/**
  * @brief 鼠标点击事件
  * @param event 事件
  * @retval 无
  * 	@arg
 */
void FinFloat::mousePressEvent(QMouseEvent *event)
{
    //记录鼠标点击位置
    if (event->button() == Qt::LeftButton)
    {
        m_drag_position = event->globalPos() - frameGeometry().topLeft();
        event->accept();
    }
}

/**
  * @brief 鼠标拖动和悬停事件
  * @param event 事件
  * @retval 无
  * 	@arg
 */
void FinFloat::mouseMoveEvent(QMouseEvent *event)
{
    //鼠标拖动
    if (event->buttons() & Qt::LeftButton)
    {
        //按住左键移动 -> 拖动整个悬浮窗
        QPoint new_pos = event->globalPos() - m_drag_position;
        //限制在虚拟桌面范围内拖动:副屏可能位于主屏左侧或上方(坐标为负),
        //因此不能用0作为边界,否则永远拖不到副屏;这里只保证窗口不会被整体拖丢
        QRect desktop = virtual_desktop_geometry();
        if (!desktop.isNull())
        {
            //窗口至少保留这么多像素落在桌面内
            const int keep_pixels = 20;
            new_pos.setX(qBound(desktop.left() - width() + keep_pixels,
                                new_pos.x(),
                                desktop.right() - keep_pixels));
            new_pos.setY(qBound(desktop.top() - height() + keep_pixels,
                                new_pos.y(),
                                desktop.bottom() - keep_pixels));
        }
        move(new_pos);
        event->accept();
    }
    //鼠标悬停
    else
    {
        if(m_settings->show.show_on_hover)
        {
//            QMutexLocker locker(&m_data_mutex);

            int index = 0;
            //横向显示计算位置,块尺寸为0时除零保护
            if(m_settings->show.orientation == ORIENTATION_H)
            {
                index = (m_settings->show.block_width > 0) ? (event->x() / m_settings->show.block_width) : 0;
            }
            //纵向显示
            else
            {
                index = (m_settings->show.block_height > 0) ? (event->y() / m_settings->show.block_height) : 0;
            }
            if(index>=0 && index<m_target_infos.size())
            {
                ShowTargetInfo &info = m_target_infos[index];
                if(!info.name.isEmpty())
                {
                    QString show_str = info.name + "\n" + QString::number(info.current_price) + "\n";
                    if(info.rate>0)
                    {
                        show_str = show_str + "+" + QString::number(info.rate,'f',2) + "%";
                    }
                    else
                    {
                        show_str = show_str + QString::number(info.rate,'f',2) + "%";
                    }
                    QToolTip::showText(event->globalPos(), show_str, this);
                }
                else
                {
                    QToolTip::hideText();
                }
            }
            else
            {
                QToolTip::hideText();
            }
        }
        event->accept();
    }
}

/**
  * @brief 鼠标双击事件
  * @param event 事件
  * @retval 无
  *     @arg
 */
void FinFloat::mouseDoubleClickEvent(QMouseEvent *event)
{
    //双击打开设置界面
    if (event->button() == Qt::LeftButton)
    {
        show_settings_window();
        event->accept();
    }
}

/**
  * @brief 鼠标右击事件
  * @param event 事件
  * @retval 无
  *     @arg
 */
void FinFloat::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu menu(this);
    //右键菜单字体跟随设置
    menu.setFont(this->font());

    //添加单次刷新
    QAction *refresh_action = menu.addAction("刷新");
    connect(refresh_action,&QAction::triggered,&m_api_poller,&ApiPoller::slot_timer_timeout);
    QAction *exit_action = menu.addAction("退出程序");
    connect(exit_action, &QAction::triggered, qApp, &QApplication::quit);

    //在鼠标位置弹出
    menu.exec(event->globalPos());
}

/**
  * @brief 使用设置项初始化界面
  * @param 无
  * @retval 无
  *     @arg
 */
void FinFloat::init_ui_by_settings()
{
    ShowSettings &show = m_settings->show;

//    QMutexLocker locker(&m_data_mutex);

    //标的数量为0时至少保留一个显示块的大小,避免窗口尺寸为0后无法再次显示
    if(m_settings->show_target_count == 0)
    {
        this->resize(qMax(1,(int)show.block_width),qMax(1,(int)show.block_height));
        m_target_infos.clear();
        m_line_group.resize(1);
        m_line_group[0].lines.clear();
        //图表模式画一条灰色斜线占位,数字模式由绘制事件显示占位符
        if(m_settings->show.mode == MODE_GRAPHICAL)
        {
            LineInfo line;
            line.color = Qt::gray;
            line.line_width = m_settings->show.line_width;
            line.start_point = QPoint(2,1);
            line.end_point = QPoint(qMax(3,(int)show.block_width - 3),qMax(2,(int)show.block_height - 2));
            m_line_group[0].lines.append(line);
        }
        update();
        return;
    }

    //横向显示计算尺寸
    if(show.orientation == ORIENTATION_H)
    {
        this->resize(m_settings->show_target_count*show.block_width,show.block_height);
    }
    //纵向
    else
    {
        this->resize(show.block_width,m_settings->show_target_count*show.block_height);
    }

    //初始化后清除所有已划线,重新给每个标的画一根灰色斜线,避免悬浮窗隐身
    m_target_infos.resize(m_settings->show_target_count);
    //图表显示
    if(m_settings->show.mode == MODE_GRAPHICAL)
    {
        m_line_group.resize(m_settings->show_target_count);
        for (int32_t i=0;i<m_settings->show_target_count;i++)
        {
            //横向显示计算位置
            if(m_settings->show.orientation == ORIENTATION_H)
            {
                m_line_group[i].lines.clear();
                LineInfo line;
                line.color = Qt::gray;
                line.line_width = m_settings->show.line_width;
                line.start_point = QPoint(2 + i*m_settings->show.block_width, 2);
                line.end_point = QPoint((i+1)*m_settings->show.block_width - 3, m_settings->show.block_height-5);
                m_line_group[i].lines.append(line);
            }
            //纵向显示
            else
            {
                m_line_group[i].lines.clear();
                LineInfo line;
                line.color = Qt::gray;
                line.line_width = m_settings->show.line_width;
                line.start_point = QPoint(2, 2 + i*m_settings->show.block_height);
                line.end_point = QPoint(m_settings->show.block_width-3, (i+1)*m_settings->show.block_height-5);
                m_line_group[i].lines.append(line);
            }
        }
    }
    //数字显示此处不处理,直接重绘处理
    else
    {
    }
    //刷新显示
    update();
}

/**
  * @brief 处理系统原生事件(响应Windows全局快捷键)
  * @param eventType:事件类型
  * @param message:事件消息
  * @param result:处理结果
  */
bool FinFloat::nativeEvent(const QByteArray &eventType, void *message, long *result)
{
    Q_UNUSED(result);
#ifdef Q_OS_WIN
    if (eventType == "windows_generic_MSG")
    {
        MSG *msg = static_cast<MSG *>(message);
        //判断是否为快捷键消息
        if (msg->message == WM_HOTKEY)
        {
            int id = static_cast<int>(msg->wParam);

            if (id == HOTKEY_ID_TOGGLE)
            {
                //切换显示/隐藏
                slot_toggle_visible();

                //事件已处理,不再向下传递
                return true;
            }
        }
    }
#endif
    return QWidget::nativeEvent(eventType, message, result);
}




