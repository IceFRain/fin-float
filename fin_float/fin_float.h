#ifndef FINFLOAT_H
#define FINFLOAT_H

#include <QWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <QMenu>
#include <QAction>
#include <QMutex>
#include <QSystemTrayIcon>
#include <windows.h>
#include "share_def.h"
#include "settings_window.h"
#include "api_poller.h"

QT_BEGIN_NAMESPACE
namespace Ui { class FinFloat; }
QT_END_NAMESPACE

//单线条的信息
typedef struct{
    QColor color;           //线条颜色
    QPoint start_point;     //起始点
    QPoint end_point;       //结束点
    int line_width;         //线宽
}LineInfo;
//线条组
typedef struct{
    QVector<LineInfo> lines;
}LineGroup;

class FinFloat : public QWidget
{
    Q_OBJECT

public:
    FinFloat(QWidget *parent = nullptr);
    ~FinFloat();

    //退出前记录悬浮窗位置到配置文件
    void save_position_on_quit(void);

public slots:
    //刷新显示槽
    void slot_refresh_info(ShowTargetInfo info);
    //设置改变槽
    void slot_settings_changed(void);
    //显示/隐藏切换,老板键与托盘菜单共用
    void slot_toggle_visible(void);

signals:
    //双击事件
    void sig_double_clicked(void);

//重写窗口事件
protected:
    //绘制事件
    void paintEvent(QPaintEvent *event) override;
    //鼠标点击事件
    void mousePressEvent(QMouseEvent *event) override;
    //鼠标移动事件
    void mouseMoveEvent(QMouseEvent *event) override;
    //鼠标双击事件
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    //鼠标右键事件
    void contextMenuEvent(QContextMenuEvent *event) override;
    //重写系统原生事件,用于接收Windows全局热键
    bool nativeEvent(const QByteArray &eventType, void *message, long *result) override;

private:
    //注册老板键全局热键(Alt+配置按键),返回是否注册成功
    bool register_boss_hotkey(char key);
    //按设置恢复悬浮窗位置,无有效记录时使用默认位置
    void restore_position(void);
    //初始化系统托盘图标,作为悬浮窗隐藏后的恢复入口
    void init_tray_icon(void);
    //显示设置界面
    void show_settings_window(void);
    //按当前显示状态刷新托盘菜单文字
    void update_tray_menu(void);

    Ui::FinFloat *ui;
    //系统托盘图标及菜单
    QSystemTrayIcon *m_tray_icon{nullptr};
    QMenu *m_tray_menu{nullptr};
    QAction *m_tray_action_toggle{nullptr};
    //记录鼠标位置,移动悬浮窗使用
    QPoint m_drag_position{0,0};
    //设置界面
    SettingsWindow m_settings_w;
    //设置项
    AllSettings *m_settings;
    //API接口
    ApiPoller m_api_poller;

    //要显示的所有线条
    QVector<LineGroup> m_line_group;
    //缓存最新的数据
    QVector<ShowTargetInfo> m_target_infos;
//    //保护m_target_infos和m_line_group
//    QMutex m_data_mutex;


    //使用设置项初始化界面
    void init_ui_by_settings(void);
};
#endif // FINFLOAT_H
