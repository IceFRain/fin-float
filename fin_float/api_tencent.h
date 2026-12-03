#ifndef APITENCENT_H
#define APITENCENT_H

#include <QObject>
#include <QTextCodec>
#include "share_def.h"
#include "api_base.h"

class ApiTencent : public ApiBase
{
    Q_OBJECT
public:
    ApiTencent();

    //获取当前信息
    int get_current_info(APIGetInfo &get_info, QNetworkAccessManager *manager) override;
    //接收数据处理
    int handle_reply(APIGetInfo &get_info, QNetworkReply *reply) override;

private:
    //按代码生成腾讯接口的市场前缀符号
    QString code_to_symbol(const QString &code);
};

#endif // APITENCENT_H
