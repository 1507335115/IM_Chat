#include"file_manager.h"
#include<sys/stat.h>
#include<cerrno>
#include<utility>

//初始化存储目录
bool FileManager::init(const std::string& dir) {
	storage_dir_ = dir;
	if (mkdir(storage_dir_.c_str(), 0755) == -1 && errno != EEXIST)
		return false;
	return true;
}
//开始上传：检验文件名和大小，打开磁盘，成功返回新分配的file_fd（失败返回0）
uint32_t FileManager::start_upload(int uploader_fd, const std::string& sender, const std::string& filename, uint64_t file_size, std::string& err_msg) {
	if (file_size == 0 || file_size > MAX_FILE_SIZE) {
		err_msg = "文件大小非法";
		return 0;
	}
	
	bool filename_ok = !filename.empty()&& filename.find("/")==std::string::npos && filename.find("\\") == std::string::npos
		&& filename.find("..") == std::string::npos && filename.find("|") == std::string::npos;
	if (!filename_ok) {
		err_msg = "文件名非法";
		return 0;
	}

	uint32_t file_id = next_file_id++;
	std::string save_path = storage_dir_ + "/" + std::to_string(file_id) + "_" + filename;
	FILE* fp = fopen(save_path.c_str(), "wb");
	if (fp == nullptr) {
		err_msg = "服务器文件打开失败";
		return 0;
	}

	SharedFileInfo file_info;
	file_info.file_id = file_id;
	file_info.sender = sender;
	file_info.filename = filename;
	file_info.file_size = file_size;
	file_info.received_size = 0;
	file_info.save_path = save_path;
	file_info.uploader_fd = uploader_fd;
	file_info.is_complete = false;
	file_info.fp = fp;

	files_.emplace(file_id, std::move(file_info));

	return file_id;
}
//写入一段上传数据块
bool FileManager::write_upload_chunk(uint32_t file_id, int uploader_fd, const char* data, size_t len) {
	auto it = files_.find(file_id);
	if (it == files_.end())
		return false;
	SharedFileInfo& f_info = it->second;
	if (f_info.is_complete || f_info.uploader_fd != uploader_fd || f_info.fp == nullptr || f_info.received_size + len > f_info.file_size)
		return false;

	if (len > 0) {
		size_t written = fwrite(data, 1, len, f_info.fp);
		if (written != len)
			return false;
		f_info.received_size += len;
	}
	return true;
}
//完成上传：关闭文件，检验总大小是否一致，成功返回true，并将文件信息指针通过out_info带出
bool FileManager::finish_upload(uint32_t file_id, int uploader_fd, SharedFileInfo& out_info, std::string& err_msg) {
	auto it = files_.find(file_id);
	if (it == files_.end()) {
		err_msg = "文件任务不存在";
		return false;
	}
	SharedFileInfo& info = it->second;
	if (info.uploader_fd != uploader_fd || info.is_complete) {
		err_msg = "非法完成上传";
		return false;
	}
	if (info.fp != nullptr) {
		fclose(info.fp);
		info.fp = nullptr;
	}
	if (info.received_size != info.file_size) {
		remove(info.save_path.c_str());
		files_.erase(it);
		err_msg = "文件接收不完整";
		return false;
	}
	else {
		info.is_complete = true;
		out_info = info;return true;
	}
}
// 清理某个断线客户端尚未上传完的残留文件和记录
void FileManager::cleanup_unfinished_by_fd(int uploader_fd) {
	for (auto it = files_.begin();it != files_.end();) {
		SharedFileInfo& info = it->second;
		if (!info.is_complete && info.uploader_fd == uploader_fd) {
			if (info.fp != nullptr) {
				fclose(info.fp);
				info.fp = nullptr;
			}
			remove(info.save_path.c_str());
			it = files_.erase(it);
		}
		else {
			it++;
		}
	}
}
//根据file_id查询已完成的文件信息（找不到返回nullptr）
const SharedFileInfo* FileManager::find_completed_file(uint32_t file_id) const {
	auto it = files_.find(file_id);
	if (it == files_.end() || !it->second.is_complete)
		return nullptr;
	return &(it->second);
}
//获取所有已完成的文件
std::vector<SharedFileInfo> FileManager::get_all_completed_files() const {
	std::vector<SharedFileInfo> result;
	for (auto it = files_.begin();it != files_.end();it++) {
		if (it->second.is_complete)
			result.push_back(it->second);
	}
	return result;
}