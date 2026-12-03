#ifndef COLORPICKERBUTTON_H
#define COLORPICKERBUTTON_H

#include <QObject>
#include <QColor>
#include <QPushButton>
#include <QColorDialog>

//颜色选择按钮类
class ColorPickerButton : public QPushButton
{
    Q_OBJECT
    //声明Q_PROPERTY方便QML或QtDesigner使用
    Q_PROPERTY(QColor color READ color WRITE set_color NOTIFY sig_color_changed)

public:
    //构造与析构函数
    explicit ColorPickerButton(QWidget *parent = nullptr);
    explicit ColorPickerButton(const QColor &init_color, QWidget *parent = nullptr);
    ~ColorPickerButton() override = default;

    //获取设置的颜色
    QColor color() const;
    //设置颜色
    void set_color(const QColor &color);

signals:
    //颜色改变时触发的信号
    void sig_color_changed(const QColor &color);

private slots:
    //按钮按下槽设置
    void slot_btn_clicked();

private:
    //更新按钮外观
    void update_button_style();

private:
    QColor m_color;
};

#endif // COLORPICKERBUTTON_H
