#ifndef WIDGET_H
#define WIDGET_H

#include <QWidget>
#include"tcp_client.h"
#include <QFile>
#include<QListWidgetItem>

QT_BEGIN_NAMESPACE
namespace Ui {
class Widget;
}
QT_END_NAMESPACE

class Widget : public QWidget
{
    Q_OBJECT

public:
    explicit Widget(TcpClient* client_,const QString& username,QWidget *parent = nullptr);
    ~Widget() override;

public slots:
    void handle_send_clicked();
    void handle_send_file_clicked();
    void handle_packet_received(const Protocol::Packet& pkt);
    void handle_disconnected();
    void handle_search_changed(const QString& keyword);
    void handle_file_item_double_clicked(QListWidgetItem* item);
    void handle_download_history_clicked();

private:
    enum class MsgRole{SELF,OTHER,SYSTEM};
    void append_message(MsgRole role,const QString& text);
    //上传
    void handle_file_upload_ack(const QByteArray& body);
    void send_file_chunks();
    void reset_upload_state(); // 关闭文件、释放指针、恢复按钮并隐藏进度条
    //下载
    void request_download(quint32 file_id);
    void handle_file_offer(const QByteArray& body);
    void handle_file_download_start(const QByteArray& body);
    void handle_file_download_data(const QByteArray& body);
    void handle_file_download_end(const QByteArray& body);
    void reset_download_state(bool delete_incomplete = false);
    void record_download_history(const QString& filename, const QString& save_path);
    bool size_to_suit_unit(QString& size);
    void handle_user_list(const QByteArray& body);

private:
    Ui::Widget *ui;
    TcpClient* client_;
    QString username_;
    //上传
    QFile* upload_file_ = nullptr;
    quint32 upload_file_id_ = 0;
    qint64 upload_total_size_ = 0;
    qint64 upload_sent_size_ = 0;
    QString upload_filename_;
    //下载
    QFile* download_file_ = nullptr;
    quint32 download_file_id_ = 0;
    qint64 download_total_size_ = 0;
    qint64 download_received_size_ = 0;
    QString download_filename_;
    QString download_save_path_;
    QString download_dir_;
};
#endif // WIDGET_H
