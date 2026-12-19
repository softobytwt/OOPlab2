#include"classes.h"
#include<iostream>



void writeblock(std::ostream& out, const char* data, size_t n, int& total) {
    out.write(data, n);
    if (!out) {
        throw std::runtime_error("writng :(");
    }
    total += n;
}

void readingAndWritingfile(std::string pathin, std::string pathout, int bufsize) {

    std::ifstream in(pathin, std::ios::binary);
    std::ofstream out(pathout, std::ios::binary);
    if (!in or !out) {
        throw std::runtime_error("opem whah");
    }

    std::vector<char> buffer(bufsize);
    auto leftbytes = std::filesystem::file_size(pathin);
    int zeros = 0;


    while (leftbytes > 0) {
        auto n = std::min(leftbytes, buffer.size());
        in.read(buffer.data(), n);
        writeblock(out, buffer.data(), n, zeros);
        if (!in) {
            throw std::runtime_error("reading whah");
        }
        for (size_t i = 0; i < n; i++) {
            if (buffer.at(i) == 0) {
                zeros++;
            }
        }
        leftbytes -= n;
    }
    


}

void gettingpaths(std::filesystem::path src, std::filesystem::path dst) {
    for (const std::filesystem::directory_entry entry : std::filesystem::recursive_directory_iterator(src)) {
        //std::cout << entry << "\n";
        if (entry.is_symlink()) {
            continue;
        }
        auto rel = entry.path().lexically_relative(src);
        //std::cout << rel << " ";
        auto target = dst / rel;
        
        if (entry.is_directory()) {
            std::filesystem::create_directories(target);
        }
        if (entry.is_regular_file()) {
            std::ofstream newf(target);
            newf.close();
            //std::cout << target << "\n";
        }



    }

}

std::vector<std::vector<std::string>> getpaths(std::string in, std::string out) {
    std::vector<std::vector<std::string>> templ;
    for (const std::filesystem::directory_entry entryfrom : std::filesystem::recursive_directory_iterator(in)) {
        for (const std::filesystem::directory_entry entryto : std::filesystem::recursive_directory_iterator(out)) {
            if (entryfrom.is_directory() or entryto.is_directory()) {
                continue;
            }
            if (entryfrom.path().lexically_relative(in) == entryto.path().lexically_relative(out)) {
                templ.push_back({ entryfrom.path().string(), entryto.path().string()});
            }

        }
    }
    return templ;
}


void runsync(std::string in, std::string out, int bufsize) {
    for (const std::filesystem::directory_entry entryfrom : std::filesystem::recursive_directory_iterator(in)) {
        for (const std::filesystem::directory_entry entryto : std::filesystem::recursive_directory_iterator(out)) {
            if (entryfrom.is_directory() or entryto.is_directory()) {
                continue;
            }
            if (entryfrom.path().lexically_relative(in) == entryto.path().lexically_relative(out)) {
                readingAndWritingfile(entryfrom.path().string(), entryto.path().string(), bufsize);
            }


        }
    }
}



boost::asio::awaitable<void> readAndWriteASYNC(std::string text, std::string filein, std::string fileout) {
    auto buf = boost::asio::buffer(text);
    auto ex = co_await boost::asio::this_coro::executor;
    //boost::asio::stream_file in(ex, filein, boost::asio::stream_file::write_only);
    boost::asio::stream_file out(ex, fileout, boost::asio::stream_file::write_only);
    //co_await boost::asio::async_read(in, buf, boost::asio::use_awaitable);
    //std::cout << buf.data() << "\n";
    co_await boost::asio::async_write(out, buf, boost::asio::use_awaitable);

    //in.close();
    out.close();
}


boost::asio::awaitable<void> openfilesASYNC(std::string filein, std::string fileout, int bufsize) {
    auto ex = co_await boost::asio::this_coro::executor;
    boost::asio::stream_file in(ex, filein, boost::asio::stream_file::read_only);
    boost::asio::stream_file out(ex, fileout, boost::asio::stream_file::write_only);
    
    size_t leftbytes = in.size();
    std::vector<char>buffer(bufsize);

    while(leftbytes>0) {
        auto n = std::min(buffer.size(), leftbytes);
        co_await boost::asio::async_read(in, boost::asio::buffer(buffer.data(), n), boost::asio::use_awaitable);
        co_await boost::asio::async_write(out, boost::asio::buffer(buffer.data(), n), boost::asio::use_awaitable);
        leftbytes -= n;
    }
    
    in.close();
    out.close();

}


void runasync(std::string in, std::string out, int bufsize, std::vector<std::vector<std::string>> paths) {
    boost::asio::io_context context;

    for (auto& pair : paths) {
        boost::asio::co_spawn(context, openfilesASYNC(pair[0], pair[1], bufsize), boost::asio::detached);
    }
    context.run();

}

void main(){
    

    int bufsize = 4;
    gettingpaths("infolder", "outfolder");
    
    std::string in = "infolder";
    std::string out = "outfolder";
    std::vector<std::vector<std::string>> paths = getpaths(in, out);

    for (auto& pair : paths) {
        std::cout << "1: " << pair[0] << "\n" << "2: " << pair[1] << "\n\n";
    }

    auto start1 = std::chrono::high_resolution_clock::now();
    runsync(in, out, bufsize);
    auto end1 = std::chrono::high_resolution_clock::now();
    std::cout <<"sync " <<std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count() << "\n";


    auto start2 = std::chrono::high_resolution_clock::now();
    runasync(in, out, bufsize, paths);
    auto end2 = std::chrono::high_resolution_clock::now();
    std::cout <<"async "<< std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();
}

