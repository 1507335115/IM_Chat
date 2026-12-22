#pragma once
#include<cstdio>
#include<cstdint>
#include<string>
#include<unordered_map>
#include<vector>

struct SharedFileInfo {
	uint32_t  file_id = 0;
	int uploader_fd = -1;  //上传者的fd
	std::string sender; //上传者用户名
	std::string filename;
	uint64_t file_size = 0; //声明的总大小
	uint64_t received_size = 0;//目前已收到的字节数
	std::string save_path; //服务端存放文件的路径，如 "./server_files/1_test.txt"
	FILE* fp = nullptr;
	bool is_complete = false; //是否已经上传完整（允许下载）
};


class FileManager {
private:
	std::string storage_dir_ = "./server_files";
	std::unordered_map<uint32_t, SharedFileInfo> files_;
	uint32_t next_file_id = 1;

public:
	static const uint64_t MAX_FILE_SIZE = 500ULL * 1024 * 1024;//限制最大500兆

	//初始化存储目录
	bool init(const std::string& dir = "./server_files");
	//开始上传：检验文件名和大小，打开磁盘，成功返回新分配的file_fd（失败返回0）
	uint32_t start_upload(int uploader_fd, const std::string& sender, const std::string& filename, uint64_t file_size, std::string& err_msg);
	//写入一段上传数据块
	bool write_upload_chunk(uint32_t file_id, int uploader_fd, const char* data, size_t len);
	//完成上传：关闭文件，检验总大小是否一致，成功返回true，并将文件信息指针通过out_info带出
	bool finish_upload(uint32_t file_id, int uploader_fd, SharedFileInfo& out_info,std::string& err_msg);
	// 清理某个断线客户端尚未上传完的残留文件和记录
	void cleanup_unfinished_by_fd(int uploader_fd);
	//根据file_id查询已完成的文件信息（找不到返回nullptr）
	const SharedFileInfo* find_completed_file(uint32_t file_id) const;
	//获取所有已完成的文件
	std::vector<SharedFileInfo> get_all_completed_files() const;

};