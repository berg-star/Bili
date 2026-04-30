#include <iostream>
#include <fstream>
#include <string>
#include <filesystem>
#include <cstdlib>
#include <vector>
#include <windows.h>
#include "json.hpp"

using json = nlohmann::json;
using namespace std;
string Utf8ToGbk(const string& utf8_str) {
    if (utf8_str.empty())
        return "";
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8_str.c_str(), -1, NULL, 0);
    wstring wstr(len, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8_str.c_str(), -1, &wstr[0], len);
    int len2 = WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, NULL, 0, NULL, NULL);
    string gbk_str(len2, 0);
    WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, &gbk_str[0],len2, NULL, NULL);
    if (!gbk_str.empty() && gbk_str.back() == '\0') {
        gbk_str.pop_back();
    }
    return gbk_str;
}
void ProduceMp4(const filesystem::path& audio_file, const filesystem::path& video_file,string& real_title) {
    filesystem::path final_file = audio_file.parent_path() / (real_title + ".mp4");
    string cmd = "ffmpeg -i \"" + audio_file.string() + "\" -i \"" +
                video_file.string() + "\" -c:v copy -c:a copy \"" + final_file.string() + "\" -y";
    int result = system(cmd.c_str());
    if (result == 0) {
        cout << "提取成功: " << final_file.filename().string() << endl;
    }
    else {
        cerr << "FFmpeg 处理失败，请检查配置。" << endl;
    }
                 
}

void ProduceM4a(const filesystem::path& audio_file, string& real_audio_title) {
    filesystem::path final_file = audio_file.parent_path() / (real_audio_title + ".m4a");
    string cmd = "ffmpeg -i \"" + audio_file.string() + "\" -c copy \"" + final_file.string() + "\" -y";
    int result = system(cmd.c_str());
    if (result == 0) {
        cout << "提取成功: " << final_file.filename().string() << endl;
    }
    else {
        cerr << "FFmpeg 处理失败，请检查配置。" << endl;
    }

}


filesystem::path CleanM4sFile(const filesystem::path& source_file, const filesystem::path& target_dir) {
    //  直接构造临时洗白文件路径
    filesystem::path clean_file = target_dir / ("clean_" + source_file.filename().string());

    cout << "\n发现目标文件: " << source_file.filename() << endl;
    cout << "即将输出临时文件至: " << clean_file.string() << endl;

    //  核心洗白逻辑 (利用局部作用域触发 RAII 释放文件锁)
    {
        ifstream in_file(source_file, ios::binary);
        if (!in_file.is_open()) {
            cerr << "打开原始文件失败！" << endl;
            return "";
        }
        ofstream out_file(clean_file, ios::binary);

        in_file.seekg(9, ios::beg);
        out_file << in_file.rdbuf();

        cout << "二进制洗白完毕，正在释放文件锁..." << endl;
    }
    return clean_file;
}

int main(int argc, char* argv[]) {
    filesystem::path target_dir;
    ifstream config_file("config.json");
    if (config_file.is_open()) {
        json config;
        config_file >> config;
        string dir_str = config["download_dir"];
        target_dir = filesystem::path(dir_str);
        cout << "成功加载配置文件，基础路径: " << target_dir.string() << endl;
    }
    else {
        cerr << "未找到配置文件" << endl;
        return -1;
    }
    //  参数校验精简
    if (argc != 2) {
        cerr << "错误：请提供 B 站视频的文件夹名称。用法: 程序名.exe <文件夹名称>" << endl;
        return -1;
    }

    //  路径拼接
     target_dir = target_dir / argv[1];

    if (!filesystem::exists(target_dir)) {
        cerr << "错误：目标文件夹不存在 -> " << target_dir << endl;
        return -1;
    }

    cout << "开始扫描文件夹: " << target_dir << endl;

    //  收集所有的 .m4s 文件
    vector<filesystem::path> m4s_files;
    filesystem::path info_file;
    for (const auto& entry : filesystem::directory_iterator(target_dir)) {
        if (!entry.is_regular_file())
            continue;
        string ext = entry.path().extension().string();
        string file_name = entry.path().filename().string();
        if (ext == ".m4s") {
            m4s_files.push_back(entry.path());
        }
        else if (file_name == "videoInfo.json") {
            info_file = file_name;
        }
        else if (file_name == ".videoInfo" && info_file.empty()) {
            info_file = file_name;
        }
    }

    string real_title = "已恢复的B站视频";
    string real_audio_title = "已恢复的B站音频";
    info_file = target_dir / info_file;
    if (!info_file.empty()) {
        ifstream in(info_file);
        try
        {
            if (in.is_open()) {
                json j;
                in >> j;
                real_title = Utf8ToGbk(j["title"].get<string>());;
                real_audio_title = real_title + "_音频";

            }
        }
        catch (const json::exception& e)
        {
            cerr << "JSON 解析标题失败，使用默认名称。" << endl;
        }
    }

    if (m4s_files.size() != 2) {
        cerr << "异常：文件夹内的 .m4s 文件数量不是 2 个！当前数量: " << m4s_files.size() << endl;
        return -1;
    }

    //  对比大小精准分类
    filesystem::path video_file, audio_file;
    if (filesystem::file_size(m4s_files[0]) > filesystem::file_size(m4s_files[1])) {
        video_file = m4s_files[0];
        audio_file = m4s_files[1];
    }
    else {
        video_file = m4s_files[1];
        audio_file = m4s_files[0];
    }

    cout << "判定完毕：" << endl;
    cout << "视频文件 -> " << video_file.filename() << " (" << filesystem::file_size(video_file) / 1024 / 1024 << " MB)" << endl;
    cout << "音频文件 -> " << audio_file.filename() << " (" << filesystem::file_size(audio_file) / 1024 / 1024 << " MB)" << endl;

    // 调用处理函数
    filesystem::path clean_video = CleanM4sFile(video_file, target_dir);
    filesystem::path clean_audio = CleanM4sFile(audio_file, target_dir);

    if (clean_audio.empty() || clean_video.empty()) {
        cerr << "洗白阶段发生错误，程序终止。" << endl;
        return -1;
    }
    //生成视频文件
    ProduceMp4(clean_audio, clean_video,real_title);
    ProduceM4a(clean_audio,real_audio_title);

    filesystem::remove(clean_audio);
    filesystem::remove(clean_video);
    cout << "临时文件已全部自动清理完毕！" << endl;
    return 0;
}