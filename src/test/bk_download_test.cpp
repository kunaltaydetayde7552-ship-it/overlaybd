/*
   Copyright The Overlaybd Authors

   Licensed under the Apache License, Version 2.0 (the "License");
*/
#include <gtest/gtest.h>
#include <photon/fs/localfs.h>
#include <photon/fs/filesystem.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstring>
#include <string>

#include "../bk_download.h"

using photon::fs::ForwardFile_Ownership;
using photon::fs::IFile;

namespace {

class AlwaysShortFile : public ForwardFile_Ownership {
public:
    explicit AlwaysShortFile(IFile *file) : ForwardFile_Ownership(file, true) {}

    ssize_t pread(void *buf, size_t count, off_t offset) override {
        (void)offset;
        if (count == 0)
            return 0;
        std::memset(buf, 'X', count - 1);
        return static_cast<ssize_t>(count - 1);
    }
};

TEST(BkDownloadTest, DoesNotWriteAfterShortRead) {
    char dir_template[] = "/tmp/overlaybd-bk-download-XXXXXX";
    ASSERT_NE(nullptr, mkdtemp(dir_template));
    const std::string dir(dir_template);
    const std::string source_path = dir + "/source";
    const std::string download_path = dir + "/" + BKDL::DOWNLOAD_TMP_NAME;

    auto source = photon::fs::open_localfile_adaptor(source_path.c_str(),
                                                      O_RDWR | O_CREAT | O_TRUNC, 0600);
    ASSERT_NE(nullptr, source);
    const char source_data[] = "data";
    ASSERT_EQ(4, source->pwrite(source_data, 4, 0));
    delete source;

    auto source_file = photon::fs::open_localfile_adaptor(source_path.c_str(), O_RDONLY);
    ASSERT_NE(nullptr, source_file);
    auto short_file = new AlwaysShortFile(source_file);
    int running = 1;
    BKDL::BkDownload download(nullptr, short_file, 4, dir, "", "test", running, 0, 1, 4);

    EXPECT_FALSE(download.download());

    auto downloaded = photon::fs::open_localfile_adaptor(download_path.c_str(), O_RDONLY);
    ASSERT_NE(nullptr, downloaded);
    char result[4] = {};
    ASSERT_EQ(4, downloaded->pread(result, sizeof(result), 0));
    EXPECT_EQ(std::string(4, '\0'), std::string(result, sizeof(result)));
    delete downloaded;

    unlink(source_path.c_str());
    unlink(download_path.c_str());
    rmdir(dir.c_str());
}

} // namespace
