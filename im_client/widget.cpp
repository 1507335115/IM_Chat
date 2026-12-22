#include "widget.h"
#include "ui_widget.h"
#include<QDateTime>
#include<QListWidgetItem>
#include<QFileDialog>
#include<QFileInfo>
#include<QCoreApplication>
#include<QtEndian>
#include<QMessageBox>
#include<QDir>
#include<QTextStream>
#include<cstring>
#include<QDialog>
#include<QVBoxLayout>
#include<QTextEdit>


Widget::Widget(TcpClient* client_,const QString& username_,QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Widget)
{
    ui->setupUi(this);
    this->client_=client_;
    this->username_=username_;
    ui->listMessages->setWordWrap(true);
    ui->labelUserInfo->setText("用户:"+username_+"|已登录");
    connect(ui->btnSend,&QPushButton::clicked,this,&Widget::handle_send_clicked);
    connect(ui->editInput,&QLineEdit::returnPressed,this,&Widget::handle_send_clicked);
    connect(ui->btnSendFile,&QPushButton::clicked,this,&Widget::handle_send_file_clicked);
    connect(this->client_,&TcpClient::packet_received,this,&Widget::handle_packet_received);
    connect(this->client_,&TcpClient::disconnected,this,&Widget::handle_disconnected);
    connect(ui->editSearch,&QLineEdit::textChanged,this,&Widget::handle_search_changed);
    ui->progressBar->setValue(0);
    ui->progressBar->setVisible(false); // 没传文件时先隐藏
    download_dir_=QCoreApplication::applicationDirPath()+"/downloads";
    QDir().mkpath(download_dir_);
    connect(ui->btnDownloadHistory,&QPushButton::clicked,this,&Widget::handle_download_history_clicked);
    connect(ui->listFiles,&QListWidget::itemDoubleClicked,this,&Widget::handle_file_item_double_clicked);
    client_->send_packet(Protocol::MsgType::USER_LIST_REQ, QByteArray());

}

Widget::~Widget()
{
    delete ui;
}

void Widget::handle_send_clicked(){
    QString text = ui->editInput->text().trimmed();
    if(text.isEmpty())
        return;
    if(client_->send_packet(Protocol::MsgType::CHAT_TEXT,text.toUtf8())){
        append_message(MsgRole::SELF,"[" + username_ + "]: "+text);
        ui->editInput->clear();
    }
}

void Widget::handle_send_file_clicked(){
    if(upload_file_!=nullptr){
        QMessageBox::warning(this,"提示","当前已有文件正在上传，请稍候");
        return;
    }
    QString path = QFileDialog::getOpenFileName(this,"选择要发送的文件");
    if(path.isEmpty())
        return;
    QFileInfo info(path);
    QString filename = info.fileName();
    qint64 file_size = info.size();
    if(filename.contains('|')||file_size<=0||file_size>500LL*1024*1024){
        QMessageBox::warning(this,"警告","文件或文件名非法");
        return;
    }
    //打开文件
    upload_file_=new QFile(path,this);
    if(!upload_file_->open(QIODevice::ReadOnly)){
        QMessageBox::warning(this,"错误","无法打开文件！");
        reset_upload_state();
        return;
    }
    //初始化状态信息
    upload_filename_=filename;
    upload_total_size_=file_size;
    upload_sent_size_=0;
    ui->btnSendFile->setEnabled(false);
    ui->progressBar->setVisible(1);
    ui->progressBar->setValue(0);
    //发送请求包
    QString msg = filename +"|"+QString::number(file_size);
    client_->send_packet(Protocol::MsgType::FILE_UPLOAD_START,msg.toUtf8());
}

void Widget::handle_packet_received(const Protocol::Packet& pkt){
    if(pkt.type==Protocol::MsgType::CHAT_TEXT)
        append_message(MsgRole::OTHER,QString::fromUtf8(pkt.body));
    else if(pkt.type==Protocol::MsgType::SYS_NOTICE)
        append_message(MsgRole::SYSTEM,QString::fromUtf8(pkt.body));
    else if(pkt.type==Protocol::MsgType::FILE_UPLOAD_ACK)
        handle_file_upload_ack(pkt.body);
    else if(pkt.type==Protocol::MsgType::FILE_OFFER)
        handle_file_offer(pkt.body);
    else if(pkt.type==Protocol::MsgType::FILE_DOWNLOAD_START)
        handle_file_download_start(pkt.body);
    else if(pkt.type==Protocol::MsgType::FILE_DOWNLOAD_DATA)
        handle_file_download_data(pkt.body);
    else if(pkt.type==Protocol::MsgType::FILE_DOWNLOAD_END)
        handle_file_download_end(pkt.body);
    else if(pkt.type==Protocol::MsgType::USER_LIST_REP)
        handle_user_list(pkt.body);
    else
        return;
}

void Widget::handle_disconnected(){
    ui->labelUserInfo->setText("用户:" + username_ + "|已断开");
    ui->listUsers->clear();
    append_message(MsgRole::SYSTEM,"服务器连接断开");
    ui->btnSend->setEnabled(false);
    reset_upload_state();
    reset_download_state(true);
    ui->btnSendFile->setEnabled(false);
}

void Widget::handle_search_changed(const QString& keyword){
    for(int i = 0;i<ui->listMessages->count();i++){
        QListWidgetItem* item = ui->listMessages->item(i);
        bool match = keyword.isEmpty()||item->text().contains(keyword,Qt::CaseInsensitive);
        item->setHidden(!match);
    }

}

void Widget::append_message(MsgRole role,const QString& text){
    QString time_str = QDateTime::currentDateTime().toString("HH:mm:ss");
    QListWidgetItem* item = new QListWidgetItem("["+time_str+"]"+text);

    if(role == MsgRole::SELF){
        item->setTextAlignment(Qt::AlignRight);
        item->setForeground(QColor("#1a73e8"));
    }
    else if(role == MsgRole::OTHER){
        item->setTextAlignment(Qt::AlignLeft);
    }
    else if(role == MsgRole::SYSTEM){
        item->setTextAlignment(Qt::AlignCenter);
        item->setForeground(QColor("#888888"));
    }
    else{
        delete item;
        return;
    }

    ui->listMessages->addItem(item);
    ui->listMessages->scrollToBottom();
    QString keywork = ui->editSearch->text();
    if(!keywork.isEmpty()&&!item->text().contains(keywork,Qt::CaseInsensitive))
        item->setHidden(true);
}

void Widget::handle_file_upload_ack(const QByteArray& body){
    QString ack = QString::fromUtf8(body);
    if(!ack.startsWith("OK")){
        QMessageBox::warning(this,"服务器响应",ack);
        reset_upload_state();
        return;
    }
    bool ok =false;
    upload_file_id_=ack.mid(3).toUInt(&ok);
    if(!ok||upload_file_id_==0||upload_file_==nullptr){
        QMessageBox::warning(this,"错误","文件上传错误");
        reset_upload_state();
        return;
    }
    send_file_chunks();
}

void Widget::send_file_chunks(){
    if(!upload_file_||upload_total_size_<=0){
        reset_upload_state();
        return;
    }

    quint32 net_id = qToBigEndian(upload_file_id_);
    const qint64 CHUNK_SIZE = 32*1024;

    while(!upload_file_->atEnd()){
        QByteArray data = upload_file_->read(CHUNK_SIZE);
        if(data.isEmpty())
            break;
        QByteArray chunk;
        chunk.append((const char*)&net_id,4);
        chunk.append(data);

        if(!client_->send_packet(Protocol::MsgType::FILE_UPLOAD_DATA,chunk)){
            QMessageBox::warning(this,"网络错误","文件发送失败");
            reset_upload_state();
            return;
        }
        upload_sent_size_+=data.size();
        int percent = (int) (upload_sent_size_*100/upload_total_size_);
        ui->progressBar->setValue(percent);
        // 仅刷新界面绘制，忽略用户点击，防止传输途中重复触发槽函数
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }
    // 所有分片发完，通知服务端结束上传
    client_->send_packet(Protocol::MsgType::FILE_UPLOAD_END,QByteArray::number(upload_file_id_));
    append_message(MsgRole::SYSTEM,"文件上传完成:"+upload_filename_);
    reset_upload_state();
}

void Widget::reset_upload_state(){
    if(upload_file_!=nullptr){
        upload_file_->close();
        delete upload_file_;
        upload_file_=nullptr;
        upload_file_id_=0;
        upload_sent_size_=0;
        upload_total_size_=0;
        upload_filename_.clear();
        ui->btnSendFile->setEnabled(true);
        if (download_file_ == nullptr)
            ui->progressBar->setVisible(false);
    }
}

void Widget::handle_file_offer(const QByteArray& body){
    QStringList infoList = QString::fromUtf8(body).split('|');
    if(infoList.size()!=4)
        return;
    bool ok;
    quint32 file_id = infoList[0].toUInt(&ok);
    if(!ok)
        return;
    QString size_str = infoList[3];
    size_to_suit_unit(size_str);
    QListWidgetItem* item = new QListWidgetItem(
        "[" + infoList[1] + "] " + infoList[2] + " (" + size_str + ")");
    item->setData(Qt::UserRole,file_id);
    ui->listFiles->addItem(item);
    append_message(MsgRole::SYSTEM,infoList[1]+"上传了文件"+infoList[2]);
}

void Widget::request_download(quint32 file_id){
    if(download_file_!=nullptr){
        QMessageBox::warning(this,"提示","请等待当前下载任务完成");
        return;
    }
    client_->send_packet(Protocol::MsgType::FILE_DOWNLOAD_REQ,QByteArray::number(file_id));
}

void Widget::handle_file_item_double_clicked(QListWidgetItem* item){
    quint32 file_id = item->data(Qt::UserRole).toUInt();
    request_download(file_id);
}

void Widget::handle_file_download_start(const QByteArray& body){
    QString rev_body = QString::fromUtf8(body);
    if(rev_body.startsWith("ERR")){
        QMessageBox::warning(this,"文件下载错误",rev_body);
        return;
    }
    QDir().mkpath(download_dir_);if (download_file_ != nullptr) {
        return; // 已有正在进行的下载任务，忽略重复/冲突的 START
    }

    QStringList infoList = rev_body.split('|');
    if(infoList.size()!=3||infoList[1].contains('/')||infoList[1].contains('\\')||infoList[1].contains(".."))
        return;

    // 初始化下载状态与进度条
    bool id_ok = false, size_ok = false;
    quint32 file_id = infoList[0].toUInt(&id_ok);
    qint64 file_size = infoList[2].toLongLong(&size_ok);
    if (!id_ok || !size_ok || file_id == 0 || file_size <= 0)
        return;
    download_file_id_ = file_id;
    download_filename_ = infoList[1];
    download_total_size_ = file_size;

    download_save_path_= download_dir_+ "/" + infoList[0] + "_" + infoList[1];
    download_file_ = new QFile(download_save_path_, this);

    if (!download_file_->open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, "下载失败", "无法创建本地文件：" + download_save_path_);
        reset_download_state(false); // 没成功打开，不删（也不存在半成品）
        return;
    }

    ui->progressBar->setVisible(true);
    ui->progressBar->setValue(0);

}
void Widget::handle_file_download_data(const QByteArray& body){
    if(body.size() < 4 || download_file_ == nullptr){
        reset_download_state(true);
        return;
    }
    quint32 file_id=0;
    memcpy(&file_id,body.constData(),4);
    file_id = qFromBigEndian(file_id);
    if(file_id!=download_file_id_)
        return;
    qint64 w_len = download_file_->write(body.constData()+4,body.size()-4);
    if(w_len!=body.size()-4){
        QMessageBox::warning(this,"错误",download_filename_+"下载失败");
        reset_download_state(true);
        return;
    }
    download_received_size_+=w_len;
    ui->progressBar->setValue(int(download_received_size_*100/download_total_size_));
}
void Widget::handle_file_download_end(const QByteArray& body){
    if(download_file_ == nullptr)
        return;

    bool ok = false;
    quint32 file_id = QString::fromUtf8(body).toUInt(&ok);
    if (!ok || file_id != download_file_id_)
        return;

    if (download_received_size_ != download_total_size_) {
        QMessageBox::warning(this, "下载失败", download_filename_ + " 接收不完整");
        reset_download_state(true);
        return;
    }

    record_download_history(download_filename_,download_save_path_);
    append_message(MsgRole::SYSTEM,download_filename_+"保存到"+download_save_path_);
    reset_download_state(false);
}
void Widget::reset_download_state(bool delete_incomplete){
    if(download_file_!=nullptr){
        download_file_->close();
        if(delete_incomplete)
            download_file_->remove();
        delete download_file_;
        download_file_=nullptr;
    }
    download_file_id_ = 0;
    download_total_size_ = 0;
    download_received_size_ = 0;
    download_filename_.clear();
    download_save_path_.clear();
    if (upload_file_ == nullptr) {
        ui->progressBar->setVisible(false);
    }
}
void Widget::record_download_history(const QString& filename, const QString& save_path){
    QFile file(download_dir_+"/download_history.txt");
    if(!file.open(QIODevice::WriteOnly|QIODevice::Append|QIODevice::Text))
        return;
    QString time_str = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    QTextStream out(&file);
    out << "[" << time_str << "] " << filename << " -> " << save_path << "\n";
    file.close();
}

void Widget::handle_download_history_clicked(){
    QFile file(download_dir_+"/download_history.txt");
    if(!file.open(QIODevice::ReadOnly|QIODevice::Text)){
        QMessageBox::warning(this,"警告","无下载记录或读取错误");
        return;
    }
    QTextStream in(&file);
    QString content = in.readAll();
    file.close();
    if (content.trimmed().isEmpty()) {
        QMessageBox::information(this, "下载记录", "暂无下载记录");
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle("下载记录");
    dialog.resize(500,320);
    QTextEdit* text_edit = new QTextEdit(&dialog);
    text_edit->setReadOnly(1);
    text_edit->setPlainText(content);
    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    layout->addWidget(text_edit);
    dialog.exec();
}

bool Widget::size_to_suit_unit(QString& size){
    if(size.isEmpty())
        return 0;
    bool ok;
    double size_num = size.toULongLong(&ok);
    if(!ok)
        return 0;
    QString units[4] = {"B","KB","MB","GB"};
    uint cnt = 0;
    while(size_num >= 1024 && cnt < 3){
        size_num/=1024;
        cnt++;
    }
    size = QString::number(size_num, 'f', cnt == 0 ? 0 : 2)+units[cnt];
    return 1;
}

void Widget::handle_user_list(const QByteArray& body){
    ui->listUsers->clear();
    QStringList users = QString::fromUtf8(body).split('|', Qt::SkipEmptyParts);
    // 第 1 条：在线人数标题（设为不可选中）
    QListWidgetItem* header = new QListWidgetItem(QString("在线用户数:"+QString::number(users.size())+"人"));
    header->setTextAlignment(Qt::AlignCenter);
    header->setForeground(QColor("#666666"));
    header->setFlags(Qt::NoItemFlags);
    ui->listUsers->addItem(header);

    for(auto it : users){
        if(it==username_){
            QListWidgetItem* item = new QListWidgetItem(it+"(我)");
            item->setForeground(QColor("#1a738e"));
            ui->listUsers->addItem(item);
        }
        else
            ui->listUsers->addItem(it);

    }
}






