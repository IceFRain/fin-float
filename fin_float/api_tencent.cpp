#include "api_tencent.h"
#include <QUrl>

ApiTencent::ApiTencent()
{

}

/**
  * @brief 按代码生成腾讯接口使用的市场前缀符号
  * @param code:标的代码
  * @return 带市场前缀的符号,无效代码返回空字符串
  */
QString ApiTencent::code_to_symbol(const QString &code)
{
    QString symbol;

    if(code.isEmpty())
    {
        return symbol;
    }

    //首位数字为港/中
    if(code.at(0).isDigit())
    {
        //5位数字为港股,6位为A股
        if(code.size() == 5)
        {
            symbol = "hk" + code;
        }
        else
        {
            switch(code[0].toLatin1())
            {
                //SZ
                case '0':
                case '3':
                //SZ_ETF
                case '1':
                    symbol = "sz" + code;
                break;

                //SH
                case '6':
                //SH_ETF
                case '5':
                    symbol = "sh" + code;
                break;

                //BJ,4/8/9开头均为北交所
                case '4':
                case '8':
                case '9':
                    symbol = "bj" + code;
                break;

                default:
                break;
            }
        }
    }
    //英文字母开头按美股处理
    else
    {
        symbol = "us" + code.toLower();
    }

    return symbol;
}

/**
  * @brief 发送获取当前信息的包
  * @param get_info 获取信息
  * @param manager 网络管理类
  * @retval 执行状态
  * \t@arg 0正常
  * \t@arg -1不支持
  * \t@arg <1其他异常
  */
int ApiTencent::get_current_info(APIGetInfo &get_info, QNetworkAccessManager *manager)
{
    QString symbol = code_to_symbol(get_info.info.code);
    if(symbol.isEmpty())
    {
        return -1;
    }

    //使用http避免依赖openssl库,行情接口同时支持http
    QString url_str = "http://qt.gtimg.cn/q=" + symbol;
    QNetworkRequest request((QUrl(url_str)));

    //设置伪装请求头,否则接口可能拒绝访问
    request.setRawHeader("Referer", "https://finance.qq.com/");
    request.setRawHeader("User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36");

    manager->get(request);

    return 0;
}

/**
  * @brief 接收数据处理
  * @param get_info 获取信息
  * @param reply 接收数据
  * @retval 执行状态
  * \t@arg 0正常
  * \t@arg -1不支持
  * \t@arg <1其他异常
  */
int ApiTencent::handle_reply(APIGetInfo &get_info, QNetworkReply *reply)
{
    int result = 0;

    QByteArray response = reply->readAll();
    //接口返回GBK编码,转为unicode
    QTextCodec *codec = QTextCodec::codecForName("GBK");
    QString content = codec ? codec->toUnicode(response) : QString::fromUtf8(response);

    //本api一次即可完成所需数据获取,剩余步骤置0
    get_info.step_flag = 0;

    //提取双引号内的数据内容
    int start_idx = content.indexOf('"');
    int end_idx = content.lastIndexOf('"');
    if(start_idx == -1 || end_idx <= start_idx)
    {
        return -3;
    }

    QString data_str = content.mid(start_idx + 1, end_idx - start_idx - 1);
    QStringList parts = data_str.split('~');

    //字段不足时按异常处理
    if(parts.size() < 35)
    {
        return -4;
    }

    //保存名称,如果是ETF/LOF,删除从ETF/LOF开始的字样
    get_info.info.name = parts[1];
    int index = get_info.info.name.indexOf("ETF");
    if (index != -1)
    {
        get_info.info.name = get_info.info.name.left(index);
    }
    index = get_info.info.name.indexOf("LOF");
    if (index != -1)
    {
        get_info.info.name = get_info.info.name.left(index);
    }

    //提取所需数据
    get_info.info.current_price = parts[3].toDouble();
    get_info.info.prev_close = parts[4].toDouble();
    get_info.info.open = parts[5].toDouble();
    get_info.info.today_high = parts[33].toDouble();
    get_info.info.today_low = parts[34].toDouble();

    return result;

/*****************fields****************
0   类型
1   名称
2   代码
3   当前价
4   昨收价
5   今开价
30  时间戳 如20261203131458
31  涨跌额
32  涨跌幅
33  今日最高
34  今日最低
***************************************/
}
