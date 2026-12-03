#include "settings_window.h"
#include "ui_settings_window.h"
#include <QRegExpValidator>

/**
  * @brief 构造函数
  * @param parent:父窗口
  * @retval 无
  * 	@arg
 */
SettingsWindow::SettingsWindow(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::SettingsWindow)
{
    ui->setupUi(this);

    //设置窗口名
    setWindowTitle("设置");

    //设置列表文字居中
    for (int i = 0; i < ui->listWidget_setting_group->count(); i++)
    {
        ui->listWidget_setting_group->item(i)->setTextAlignment(Qt::AlignCenter);
    }
    //设置版本号
    ui->label_version->setText(SOFT_VERSION);
    QString bt = QString(__DATE__ " " __TIME__).simplified();
    QDateTime dt = QLocale(QLocale::English).toDateTime(bt, "MMM d yyyy HH:mm:ss");
    ui->label_build_time->setText(dt.toString("yyyy.MM.dd HH:mm:ss"));

    //设置列表选择和页面切换连接
    connect(ui->listWidget_setting_group,&QListWidget::currentRowChanged,ui->stackedWidget_settings,&QStackedWidget::setCurrentIndex);

    //设置按钮连接
    connect(ui->pushButton_show_change_cancel,&QPushButton::clicked,this,&SettingsWindow::slot_pb_change_cancel_clicked);
    connect(ui->pushButton_show_change_save,&QPushButton::clicked,this,&SettingsWindow::slot_pb_change_save_clicked);
    connect(ui->pushButton_target_add,&QPushButton::clicked,this,&SettingsWindow::slot_pb_target_add_clicked);
    connect(ui->pushButton_target_del,&QPushButton::clicked,this,&SettingsWindow::slot_pb_target_del_clicked);
    connect(ui->pushButton_project_url_github,&QPushButton::clicked,this,&SettingsWindow::slot_pb_project_url_github_clicked);
    connect(ui->pushButton_project_url_gitee,&QPushButton::clicked,this,&SettingsWindow::slot_pb_project_url_gitee_clicked);
    connect(ui->pushButton_reset_settings,&QPushButton::clicked,this,&SettingsWindow::slot_pb_reset_settings_clicked);

    //下拉框连接
    connect(ui->comboBox_show_mode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,&SettingsWindow::slot_cb_show_mode_changed);

    //默认选择第一组设置项
    ui->listWidget_setting_group->setCurrentRow(0);
    //设置表头
    ui->treeWidget_target->setHeaderLabels(QStringList() << "显示" << "代码" << "备注");
    ui->treeWidget_target->headerItem()->setTextAlignment(0, Qt::AlignCenter);
    ui->treeWidget_target->header()->setSectionResizeMode(0, QHeaderView::Fixed);
    ui->treeWidget_target->headerItem()->setTextAlignment(1, Qt::AlignCenter);
    ui->treeWidget_target->headerItem()->setTextAlignment(2, Qt::AlignCenter);
    ui->treeWidget_target->setColumnWidth(0, 58);
    ui->treeWidget_target->setColumnWidth(1, 150);
    ui->treeWidget_target->header()->setStretchLastSection(true);  // 最后一列自动填满

    //读取配置文件
    read_settings_from_file();

    //老板键只接受单个字母或数字
    ui->lineEdit_show_boss_key->setValidator(new QRegExpValidator(QRegExp("[A-Za-z0-9]"),this));
    ui->lineEdit_show_boss_key->setMaxLength(1);
}

/**
  * @brief 析构函数
  * @param 无
  * @retval 无
  * 	@arg
 */
SettingsWindow::~SettingsWindow()
{
    delete ui;
}

/**
  * @brief 获取设置项指针
  * @param 无
  * @retval 设置项指针
  * 	@arg
 */
AllSettings *SettingsWindow::get_settings_pointer()
{
    return &m_settings;
}

/**
  * @brief 从文件中读取设置
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::read_settings_from_file()
{
    QFile file("settings.json");
    QJsonObject root;
    if (!file.open(QIODevice::ReadOnly))
    {
        qDebug() << "settings.json open failed, use default settings";
    }
    else
    {
        QJsonParseError error;
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
        file.close();

        if (error.error == QJsonParseError::NoError)
        {
            root = doc.object();
        }
        else
        {
            qDebug() << "JSON parse failed:" << error.errorString()<<", use default settings";
        }
    }

    //显示组
    QJsonObject show  = root["show"].toObject();
    m_settings.show.api = show["api"].toInt(0);
    m_settings.show.orientation = show["orientation"].toInt(0);
    m_settings.show.mode = show["mode"].toInt(0);
    m_settings.show.line_width = show["line_width"].toInt(1);
    m_settings.show.show_on_hover = show["show_on_hover"].toInt(1);
    m_settings.show.font_family = show["font_family"].toString("MiSans");
    m_settings.show.font_point_size = show["font_point_size"].toInt(10);
    m_settings.show.block_width = show["block_width"].toInt(11);
    m_settings.show.block_height = show["block_height"].toInt(20);
    m_settings.show.update_interval = show["update_interval"].toInt(5);
    //新增项给默认值,兼容旧配置文件:缺少这些键时保持原有显示行为
    m_settings.show.visible = show["visible"].toInt(1);
    m_settings.show.save_position = show["save_position"].toInt(0);
    m_settings.show.pos_x = show["pos_x"].toInt(0);
    m_settings.show.pos_y = show["pos_y"].toInt(0);
    QString boss_key = show["boss_key"].toString("E").trimmed();
    m_settings.show.boss_key = boss_key.isEmpty() ? 'E' : boss_key.at(0).toLatin1();
    //图形显示相关,旧配置缺少这些键时沿用改动前的默认颜色和范围
    m_settings.show.min_price_range = show["min_price_range"].toDouble(0.01);
    m_settings.show.prev_close_color = QColor(show["prev_close_color"].toString("#ffbababa"));
    m_settings.show.up_color = QColor(show["up_color"].toString("#fff08080"));
    m_settings.show.down_color = QColor(show["down_color"].toString("#ff90ee90"));
    //涨跌对比基准,旧配置默认按昨收比较
    m_settings.show.compare_base = show["compare_base"].toInt(COMPARE_TO_PREV_CLOSE);

    //标的组
    m_settings.target.clear();
    m_settings.show_target_count = 0;
    QJsonArray targetArray = root["target"].toArray();
    for (const QJsonValue &val : targetArray)
    {
        QJsonObject obj = val.toObject();
        TargetInfo info;
        info.enabled  = obj["enabled"].toInt(1);
        if(info.enabled)
        {
            m_settings.show_target_count++;
        }
        info.code     = obj["code"].toString();
        info.tips     = obj["tips"].toString();
        m_settings.target.append(info);
    }

    init_ui_by_settings();
}

/**
  * @brief 写入设置到文件
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::save_settings_to_file()
{
    //从界面读取当前的配置
    m_settings.show.api = ui->comboBox_show_api->currentIndex();
    m_settings.show.orientation = ui->comboBox_show_orientation->currentIndex();
    m_settings.show.mode = ui->comboBox_show_mode->currentIndex();
    m_settings.show.line_width = ui->spinBox_show_line_width->value();
    m_settings.show.show_on_hover = ui->checkBox_show_on_hover->isChecked();
    m_settings.show.font_family = ui->comboBox_font_family->currentText();
    m_settings.show.font_point_size = ui->comboBox_font_point_size->currentText().toInt();
    m_settings.show.block_width = ui->spinBox_show_block_width->value();
    m_settings.show.block_height = ui->spinBox_show_block_height->value();
    m_settings.show.update_interval = ui->spinBox_update_interval->value();
    //悬浮窗显示与位置记忆
    m_settings.show.visible = ui->checkBox_show_visible->isChecked() ? 1 : 0;
    m_settings.show.save_position = ui->checkBox_show_save_position->isChecked() ? 1 : 0;
    QString boss_key = ui->lineEdit_show_boss_key->text().trimmed().toUpper();
    m_settings.show.boss_key = boss_key.isEmpty() ? 'E' : boss_key.at(0).toLatin1();
    m_settings.show.min_price_range = ui->spinBox_show_min_price_range->value()/100.0;
    m_settings.show.prev_close_color = ui->btn_show_prev_close_color->color();
    m_settings.show.up_color = ui->btn_show_up_color->color();
    m_settings.show.down_color = ui->btn_show_down_color->color();
    m_settings.show.compare_base = ui->comboBox_show_compare_base->currentIndex();
    //读取标的列表
    m_settings.target.clear();
    m_settings.show_target_count = 0;
    for (int i = 0; i < ui->treeWidget_target->topLevelItemCount(); i++)
    {
        QTreeWidgetItem *item = ui->treeWidget_target->topLevelItem(i);
        TargetInfo info;
        info.enabled = (item->checkState(0) == Qt::Checked) ? 1 : 0;
        if(info.enabled)
        {
            m_settings.show_target_count++;
        }
        info.code    = item->text(1);
        info.tips    = item->text(2);
        m_settings.target.append(info);
    }

    //显示部分
    QJsonObject show;
    show["api"]            = m_settings.show.api;
    show["orientation"]    = m_settings.show.orientation;
    show["mode"]           = m_settings.show.mode;
    show["line_width"]     = m_settings.show.line_width;
    show["show_on_hover"]  = m_settings.show.show_on_hover;
    show["font_family"]    = m_settings.show.font_family;
    show["font_point_size"]= m_settings.show.font_point_size;
    show["block_width"]    = m_settings.show.block_width;
    show["block_height"]   = m_settings.show.block_height;
    show["update_interval"]   = m_settings.show.update_interval;
    show["visible"]        = m_settings.show.visible;
    show["save_position"]  = m_settings.show.save_position;
    show["pos_x"]          = m_settings.show.pos_x;
    show["pos_y"]          = m_settings.show.pos_y;
    show["boss_key"]       = QString(QChar(m_settings.show.boss_key));
    show["min_price_range"] = m_settings.show.min_price_range;
    show["prev_close_color"] = m_settings.show.prev_close_color.name(QColor::HexArgb);
    show["up_color"]       = m_settings.show.up_color.name(QColor::HexArgb);
    show["down_color"]     = m_settings.show.down_color.name(QColor::HexArgb);
    show["compare_base"]   = m_settings.show.compare_base;

    //标的部分
    QJsonArray targetArray;
    for (const TargetInfo &info : m_settings.target)
    {
        QJsonObject obj;
        obj["enabled"] = info.enabled;
        obj["code"]    = info.code;
        obj["tips"]    = info.tips;
        targetArray.append(obj);
    }

    //组装根对象
    QJsonObject root;
    root["show"]   = show;
    root["target"] = targetArray;

    //写文件
    QFile file("settings.json");
    if (!file.open(QIODevice::WriteOnly))
    {
        qDebug() << "settings.json save failed";
        return;
    }
    file.write(QJsonDocument(root).toJson());
    file.close();
}

/**
  * @brief 设置保存按钮点击槽
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::slot_pb_change_save_clicked()
{
    //二次确认
    QMessageBox::StandardButton btn = QMessageBox::question(
        this, "确认", "要保存更改吗？");

    if (btn == QMessageBox::Yes)
    {
        save_settings_to_file();
        //发送设置项变化信号
        emit sig_settings_changed();
    }
}

/**
  * @brief 设置取消保存按钮点击槽
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::slot_pb_change_cancel_clicked()
{
    //二次确认
    QMessageBox::StandardButton btn = QMessageBox::question(
        this, "确认", "要撤销所有更改吗？");

    if (btn == QMessageBox::Yes)
    {
        read_settings_from_file();
    }
}

/**
  * @brief 增加标的点击槽
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::slot_pb_target_add_clicked()
{
    QTreeWidgetItem *item = new QTreeWidgetItem(ui->treeWidget_target);
    item->setCheckState(0,Qt::Checked);
    item->setText(1,"0");
    item->setText(2,"");
    item->setTextAlignment(1, Qt::AlignCenter);
    item->setTextAlignment(2, Qt::AlignCenter);
    item->setFlags(item->flags() | Qt::ItemIsEditable);
}

/**
  * @brief 删除标的点击槽
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::slot_pb_target_del_clicked()
{
    QTreeWidgetItem *item = ui->treeWidget_target->currentItem();
    if (item)
    {
        delete item;
    }
}

/**
  * @brief 项目gitee源点击槽
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::slot_pb_project_url_gitee_clicked()
{
    QDesktopServices::openUrl(QUrl("https://gitee.com/IceFRain/fin-float"));
}

/**
  * @brief 项目github源点击槽
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::slot_pb_project_url_github_clicked()
{
    QDesktopServices::openUrl(QUrl("https://github.com/IceFRain/fin-float"));
}

/**
  * @brief 设置初始化按钮点击槽
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::slot_pb_reset_settings_clicked()
{
    //二次确认
    QMessageBox::StandardButton btn = QMessageBox::question(
        this, "确认", "要重置所有设置吗？");

    if (btn == QMessageBox::Yes)
    {
        //删除当前设置文件后,重新读取数据,设置为默认值
        QFile::remove("./settings.json");
        read_settings_from_file();
        save_settings_to_file();
        emit sig_settings_changed();
    }
}

/**
  * @brief 显示模式改变槽
  * @param current_index 当前选项序号
  * @retval 无
  * 	@arg
 */
void SettingsWindow::slot_cb_show_mode_changed(int current_index)
{
    //根据模式给出建议尺寸
    switch (current_index)
    {
        //图表
        case 0:
            ui->spinBox_show_block_width->setValue(11);
            ui->spinBox_show_block_height->setValue(20);
        break;

        //文字
        case 1:
            ui->spinBox_show_block_width->setValue(95);
            ui->spinBox_show_block_height->setValue(20);
        break;
    }
}

/**
  * @brief 重写关闭事件
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::closeEvent(QCloseEvent *event)
{
    uint8_t changed_flag=0;
    //先比较标的列表
    if(ui->treeWidget_target->topLevelItemCount() != m_settings.target.size())
    {
        changed_flag = 1;
    }
    else
    {
        for (int i = 0; i < ui->treeWidget_target->topLevelItemCount(); i++)
        {
            QTreeWidgetItem *item = ui->treeWidget_target->topLevelItem(i);
            TargetInfo &info = m_settings.target[i];
            if(     info.enabled != ((item->checkState(0) == Qt::Checked) ? 1 : 0)
                ||  info.code != item->text(1)
                ||  info.tips != item->text(2))
            {
                changed_flag = 1;
                break;
            }
        }
    }
    //再比较标的列表外的
    if(!changed_flag)
    {
        if(m_settings.show.api != ui->comboBox_show_api->currentIndex()){
            changed_flag = 1;
        }else if(m_settings.show.orientation != ui->comboBox_show_orientation->currentIndex()){
            changed_flag = 1;
        }else if(m_settings.show.mode != ui->comboBox_show_mode->currentIndex()){
            changed_flag = 1;
        }else if(m_settings.show.line_width != ui->spinBox_show_line_width->value()){
            changed_flag = 1;
        }else if(m_settings.show.show_on_hover != ui->checkBox_show_on_hover->isChecked()){
            changed_flag = 1;
        }else if(m_settings.show.font_family != ui->comboBox_font_family->currentText()){
            changed_flag = 1;
        }else if(m_settings.show.font_point_size != ui->comboBox_font_point_size->currentText().toInt()){
            changed_flag = 1;
        }else if(m_settings.show.block_width != ui->spinBox_show_block_width->value()){
            changed_flag = 1;
        }else if(m_settings.show.block_height != ui->spinBox_show_block_height->value()){
            changed_flag = 1;
        }else if(m_settings.show.update_interval != ui->spinBox_update_interval->value())
        {
            changed_flag = 1;
        }else if(m_settings.show.visible != (ui->checkBox_show_visible->isChecked() ? 1 : 0))
        {
            changed_flag = 1;
        }else if(m_settings.show.save_position != (ui->checkBox_show_save_position->isChecked() ? 1 : 0))
        {
            changed_flag = 1;
        }else if(QString(QChar(m_settings.show.boss_key)).toUpper() != ui->lineEdit_show_boss_key->text().trimmed().toUpper())
        {
            changed_flag = 1;
        }else if(m_settings.show.min_price_range != ui->spinBox_show_min_price_range->value()/100.0)
        {
            changed_flag = 1;
        }else if(m_settings.show.prev_close_color != ui->btn_show_prev_close_color->color())
        {
            changed_flag = 1;
        }else if(m_settings.show.up_color != ui->btn_show_up_color->color())
        {
            changed_flag = 1;
        }else if(m_settings.show.down_color != ui->btn_show_down_color->color())
        {
            changed_flag = 1;
        }else if(m_settings.show.compare_base != ui->comboBox_show_compare_base->currentIndex())
        {
            changed_flag = 1;
        }
    }

    //存在修改则提示是否保存
    if (changed_flag)
    {
        QMessageBox::StandardButton btn = QMessageBox::question(
            this, "确认", "设置已修改,是否保存?");

        if (btn == QMessageBox::Yes)
        {
            save_settings_to_file();
            //发送设置项变化信号
            emit sig_settings_changed();
            event->accept();
        }
        else
        {
            read_settings_from_file();
            event->accept();
        }
    }
    else
    {
        event->accept();
    }
}


/**
  * @brief 界面按配置初始化
  * @param 无
  * @retval 无
  * 	@arg
 */
void SettingsWindow::init_ui_by_settings()
{
    //添加设置项
    ui->comboBox_show_api->clear();
    ui->comboBox_show_api->addItem("sina",API_SINA);
    ui->comboBox_show_api->addItem("east",API_EAST);
    ui->comboBox_show_api->addItem("tencent",API_TENCENT);
    ui->comboBox_show_orientation->clear();
    ui->comboBox_show_orientation->addItem("横向",ORIENTATION_H);
    ui->comboBox_show_orientation->addItem("纵向",ORIENTATION_V);
    ui->comboBox_show_mode->clear();
    ui->comboBox_show_mode->addItem("图形",MODE_GRAPHICAL);
    ui->comboBox_show_mode->addItem("数字",MODE_NUMERIC);
    ui->comboBox_show_compare_base->clear();
    ui->comboBox_show_compare_base->addItem("昨收",COMPARE_TO_PREV_CLOSE);
    ui->comboBox_show_compare_base->addItem("今开",COMPARE_TO_OPEN);
    //字体设置项
    QFontDatabase fontDatabase;
    QStringList families = fontDatabase.families();
    ui->comboBox_font_family->clear();
    ui->comboBox_font_family->addItems(families);
    QStringList sizes;
    sizes << "6" << "7" << "8" << "9" << "10" << "10.5" << "11" << "12"
          << "14" << "16" << "18" << "20" << "22" << "24" << "26" << "28";
    ui->comboBox_font_point_size->clear();
    ui->comboBox_font_point_size->addItems(sizes);

    //按读取到的配置进行初始化
    ui->comboBox_show_api->setCurrentIndex(m_settings.show.api);
    ui->comboBox_show_orientation->setCurrentIndex(m_settings.show.orientation);
    ui->comboBox_show_mode->setCurrentIndex(m_settings.show.mode);
    ui->comboBox_show_compare_base->setCurrentIndex(m_settings.show.compare_base);
    ui->spinBox_show_line_width->setValue(m_settings.show.line_width);
    ui->checkBox_show_on_hover->setChecked(m_settings.show.show_on_hover);
    ui->comboBox_font_family->setCurrentText(m_settings.show.font_family);
    ui->comboBox_font_point_size->setCurrentText(QString::number(m_settings.show.font_point_size));
    ui->spinBox_show_block_width->setValue(m_settings.show.block_width);
    ui->spinBox_show_block_height->setValue(m_settings.show.block_height);
    ui->spinBox_update_interval->setValue(m_settings.show.update_interval);
    ui->checkBox_show_visible->setChecked(m_settings.show.visible != 0);
    ui->checkBox_show_save_position->setChecked(m_settings.show.save_position != 0);
    ui->lineEdit_show_boss_key->setText(QString(QChar(m_settings.show.boss_key)).toUpper());
    ui->spinBox_show_min_price_range->setValue(m_settings.show.min_price_range*100.0);
    ui->btn_show_prev_close_color->set_color(m_settings.show.prev_close_color);
    ui->btn_show_up_color->set_color(m_settings.show.up_color);
    ui->btn_show_down_color->set_color(m_settings.show.down_color);

    //填充标的数据
    ui->treeWidget_target->clear();
    ui->treeWidget_target->setHeaderLabels(QStringList() << "显示" << "代码" << "备注");
    for (const TargetInfo &info : m_settings.target)
    {
        QTreeWidgetItem *item = new QTreeWidgetItem(ui->treeWidget_target);
        item->setCheckState(0, info.enabled ? Qt::Checked : Qt::Unchecked);
        item->setText(1, info.code);
        item->setText(2, info.tips);
        item->setTextAlignment(1, Qt::AlignCenter);
        item->setTextAlignment(2, Qt::AlignCenter);
        item->setFlags(item->flags() | Qt::ItemIsEditable);
    }
}

/**
  * @brief 保存悬浮窗位置到配置文件
  * @param x:悬浮窗左上角x
  * @param y:悬浮窗左上角y
  * @retval 无
  */
void SettingsWindow::save_float_position(int x,int y)
{
    //未开启位置记忆时不写盘
    if(!m_settings.show.save_position)
    {
        return;
    }

    m_settings.show.pos_x = x;
    m_settings.show.pos_y = y;

    //只更新配置文件中的位置字段,避免把界面上尚未保存的修改一并写入
    QFile file("settings.json");
    if (!file.open(QIODevice::ReadOnly))
    {
        qDebug() << "settings.json open failed, skip saving float position";
        return;
    }
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    file.close();
    if (error.error != QJsonParseError::NoError)
    {
        qDebug() << "JSON parse failed:" << error.errorString() << ", skip saving float position";
        return;
    }

    QJsonObject root = doc.object();
    QJsonObject show = root["show"].toObject();
    show["pos_x"] = x;
    show["pos_y"] = y;
    root["show"] = show;

    if (!file.open(QIODevice::WriteOnly))
    {
        qDebug() << "settings.json save failed, skip saving float position";
        return;
    }
    file.write(QJsonDocument(root).toJson());
    file.close();
}

