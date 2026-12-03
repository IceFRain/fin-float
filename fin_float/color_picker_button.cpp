#include "color_picker_button.h"

/**
  * @brief 构造函数
  * @param parent:父窗口
 */
ColorPickerButton::ColorPickerButton(QWidget *parent)
    : QPushButton(parent)
    , m_color(Qt::white)
{
    //使用比应用默认字体小2个pt的字体
    QFont btnFont = this->font();
    if (btnFont.pointSize() > 2)
    {
        btnFont.setPointSize(btnFont.pointSize() - 2);
    }
    setFont(btnFont);

    update_button_style();
    connect(this, &QPushButton::clicked, this, &ColorPickerButton::slot_btn_clicked);
}

/**
  * @brief 构造函数
  * @param init_color:初始化颜色
  * @param parent:父窗口
 */
ColorPickerButton::ColorPickerButton(const QColor &init_color, QWidget *parent)
    : QPushButton(parent)
    , m_color(init_color)
{
    //使用比应用默认字体小2个pt的字体
    QFont btnFont = this->font();
    if (btnFont.pointSize() > 2)
    {
        btnFont.setPointSize(btnFont.pointSize() - 2);
    }
    setFont(btnFont);

    update_button_style();
    connect(this, &QPushButton::clicked, this, &ColorPickerButton::slot_btn_clicked);
}

/**
  * @brief 获取设置的颜色
  * @return 当前的颜色
 */
QColor ColorPickerButton::color() const
{
    return m_color;
}

/**
  * @brief 设置颜色
  * @param color:要设置的颜色
 */
void ColorPickerButton::set_color(const QColor &color)
{
    if (!color.isValid() || m_color == color)
    {
        return;
    }

    m_color = color;
    update_button_style();
    emit sig_color_changed(m_color);
}

/**
  * @brief 按钮按下槽设置
 */
void ColorPickerButton::slot_btn_clicked()
{
    QColorDialog dialog(m_color, this);
    dialog.setWindowTitle(tr("选择颜色"));

    //开启Alpha通道
    dialog.setOption(QColorDialog::ShowAlphaChannel, true);
    //避免尺寸告警
    dialog.adjustSize();

    if (dialog.exec() == QDialog::Accepted)
    {
        set_color(dialog.selectedColor());
    }
}

/**
  * @brief 更新按钮外观
 */
void ColorPickerButton::update_button_style()
{
    //智能计算前景色,当背景色较暗时显示白字,较亮时显示黑字
    QString textColor = (m_color.lightness() < 128) ? "#FFFFFF" : "#000000";

    //格式化样式表,带有Hex色值,支持alpha通道
    QString style = QString(
        "ColorPickerButton {"
        "   background-color: %1;"
        "   color: %2;"
        "   border: 1px solid #8F8F8F;"
        "   border-radius: 0px;"
        "   padding: 4px;"
        "}"
        "ColorPickerButton:hover {"
        "   border-color: #0078D7;"
        "}"
        "ColorPickerButton:pressed {"
        "   border-color: #005499;"
        "}"
    ).arg(m_color.name(QColor::HexArgb), textColor);

    setStyleSheet(style);

    //按钮文本更新为十六进制颜色值
    setText(m_color.name(QColor::HexRgb).toUpper());
}
