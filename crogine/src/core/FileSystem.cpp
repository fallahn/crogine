/*-----------------------------------------------------------------------

Matt Marchant 2017 - 2026
http://trederia.blogspot.com

crogine - Zlib license.

This software is provided 'as-is', without any express or
implied warranty.In no event will the authors be held
liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute
it freely, subject to the following restrictions :

1. The origin of this software must not be misrepresented;
you must not claim that you wrote the original software.
If you use this software in a product, an acknowledgment
in the product documentation would be appreciated but
is not required.

2. Altered source versions must be plainly marked as such,
and must not be misrepresented as being the original software.

3. This notice may not be removed or altered from any
source distribution.

-----------------------------------------------------------------------*/

#ifndef __ANDROID__
#include "tinyfiledialogs.h"
#endif
#include <crogine/core/App.hpp>
#include <crogine/core/FileSystem.hpp>
#include <crogine/core/Log.hpp>
#include <crogine/detail/IOStream.hpp>

#include "../detail/miniz/miniz.h"

#include <sys/types.h>
#include <sys/stat.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>


//TODO check this macro works on all windows compilers
//(only tested in VC right now)
#ifdef _WIN32
#include <Windows.h>
#include <shlobj.h>
#define PATH_SEPARATOR_CHAR '\\'
#define PATH_SEPARATOR_STRING "\\"
#ifdef _MSC_VER
#include <direct.h> //gcc doesn't use this
#endif //_MSC_VER
#else
#include <libgen.h>
#include <dirent.h>

#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

#define PATH_SEPARATOR_CHAR '/'
#define PATH_SEPARATOR_STRING "/"

#ifdef __linux__
#define MAX_PATH 512
#include <string.h>
#include <stdlib.h>

#elif defined(__APPLE__)
#define MAX_PATH PATH_MAX
#endif

#endif //_WIN32

#define SDL_DIALOGUES

namespace
{
    std::vector<std::pair<std::string, std::string>> parseFileFilterSDL(const std::string& filter)
    {
        std::vector<std::pair<std::string, std::string>> retVal;

        std::string current;
        std::stringstream ss(filter);
        while (std::getline(ss, current, ','))
        {
            retVal.emplace_back(current + " Files", current);
        }

        if (retVal.empty())
        //if (filter.empty())
        {
            retVal.emplace_back("All Files", "*");
        }
        //else
        //{
        //    auto& list = retVal.emplace_back(filter, filter);
        //    std::replace(list.second.begin(), list.second.end(), ',', ';');
        //}

        return retVal;
    }

    std::vector<std::string> parseFileFilter(const std::string& filter)
    {
        std::vector<std::string> retVal;

        std::string current;
        std::stringstream ss(filter);
        while (std::getline(ss, current, ','))
        {
            retVal.push_back("*." + current);
        }
        return retVal;
    }


    struct FileDialogueCallbackResult final
    {
        std::filesystem::path result;
        std::atomic_bool hasResult = false;

        ~FileDialogueCallbackResult()
        {
            hasResult = true;
        }
    };

    static constexpr auto ThreadSleepTime = std::chrono::milliseconds(3);
}

using namespace cro;

static inline bool doArchive(const std::vector<std::pair<std::filesystem::path, std::filesystem::path>>& fileList,
                            const std::filesystem::path& archive, const std::function<void(float)>& callback = {})
{
    float progress = 0.f;

    IOStream inputFile;
    std::uint32_t addedCount = 0;
    for (const auto& [fileSrc, fileDst] : fileList)
    {
        if (fileDst.has_root_name())
        {
            LogW << "Absolute file path " << fileDst << " skipped (we can't infer the directory structure)" << std::endl;
            continue;
        }

        if (!FileSystem::fileExists(fileSrc))
        {
            LogW << "Input file " << fileSrc << " doesn't exist - skipping..." << std::endl;
            continue;
        }

        std::vector<std::uint8_t> buffer;
        if (!inputFile.open(fileSrc, "rb"))
        {
            LogW << "Failed opening " << fileSrc << " - skipping..." << std::endl;
            continue;
        }


        buffer.resize(SDL_GetIOSize(inputFile.filePtr()));
        if (SDL_ReadIO(inputFile.filePtr(), buffer.data(), buffer.size()) != buffer.size())
        {
            LogW << "Failed to read " << fileSrc << " into memory - skipping...";
            continue;
        }

        mz_zip_error err = MZ_ZIP_NO_ERROR;
        const auto status = mz_zip_add_mem_to_archive_file_in_place_v2(U8PATH_CAST(archive), U8PATH_CAST(fileDst), buffer.data(), buffer.size(), nullptr, 0, MZ_BEST_COMPRESSION, &err);
        if (status == MZ_FALSE)
        {
            const auto error = mz_zip_get_error_string(err);
            LogE << fileSrc.filename() << ": failed to add to archive " << archive << " - " << error << std::endl;
        }
        else
        {
#ifdef CRO_DEBUG_
            LogI << "Added " << fileSrc.filename() << " to " << archive.filename() << std::endl;
#endif
            addedCount++;

            progress = static_cast<float>(addedCount) / fileList.size();
            if (callback)
            {
                callback(progress);
            }
        }
    }
    progress = 1.f;

    if (callback)
    {
        callback(progress);
    }

    return addedCount == fileList.size();
}


std::vector<std::filesystem::path> FileSystem::listFiles(const std::filesystem::path& path, const std::source_location location)
{
    std::vector<std::filesystem::path> results = IOResource::listFiles(path);

    if (results.empty())
    {
        std::error_code ec;
        std::filesystem::directory_iterator it(path, ec);

        if (ec)
        {
#ifdef CRO_DEBUG_
            //nice inconsistency in the meaning of filename here...
            LogW << "List files: " << path << " " << ec.message() << " at " << std::filesystem::path(location.file_name()).filename() << ", line " << location.line() << std::endl;
#endif
            return results;
        }

        for (const auto& dir : it)
        {
            if (dir.is_regular_file())
            {
                results.push_back(dir.path().filename());
            }
        }
    }
    return results;
}

std::filesystem::path FileSystem::getFileExtension(const std::filesystem::path& path)
{
    //yes this is clearly easier to call immediately instead of this function :)
    return path.extension();
}

std::filesystem::path FileSystem::getFileName(const std::filesystem::path& path)
{
    //same as above :)
    return path.filename();
}

std::filesystem::path FileSystem::getFilePath(const std::filesystem::path& path)
{
    return path.parent_path();
}

bool FileSystem::fileExists(const std::filesystem::path& path)
{
    if (!IOResource::exists(path))
    {
        std::error_code ec;
        return std::filesystem::exists(path, ec);
    }
    return true;
}

bool FileSystem::createDirectory(const std::filesystem::path& path)
{
    //if this throws here check the path passed in.
    std::error_code ec;
    if (!std::filesystem::create_directories(path, ec))
    {
        //this might be 0 if the directory already exists
        if (ec.value() != 0)
        {
            std::stringstream ss;
            ss << ec.message() << " - Error Code: " << ec.value();

            //TODO these are WinAPI error codes - haven't tested
            //other platforms to see if these are what they report.
            switch (ec.value())
            {
            default: ss << " (unknown error)"; break;
            case 1: ss << " (invalid function)"; break;
            case 2: ss << " (file not found)"; break;
            case 3: ss << " (path not found)"; break;
            case 5: ss << " (access denied)"; break;
            case 8: ss << " (not enough memory)"; break;
            case 18: ss << " (no more files)"; break;
            case 32: ss << " (sharing violation)"; break;
            case 50: ss << " (not supproted)"; break;
            case 53: ss << " (bad netpath)"; break;
            case 80: ss << " (file exists)"; break;
            case 87: ss << " (invalid parameter)"; break;
            case 122: ss << " (insufficient buffer)"; break;
            case 123: ss << " (invalid name)"; break;
            case 145: ss << " (directory not empty)"; break;
            case 183: ss << " (already exists)"; break;
            case 206: ss << " (filename exceeds range)"; break;
            case 267: ss << " (invalid directory name)"; break;
            case 4393: ss << " (reparse tag invalid)"; break;
            }

            Logger::log(ss.str(), Logger::Type::Error, Logger::Output::All);
        }
        return false;
    }
    return true;
}

bool FileSystem::directoryExists(const std::filesystem::path& path)
{
    if (!IOResource::exists(path))
    {
        std::filesystem::directory_entry d = std::filesystem::directory_entry(path);
        return d.exists();
    }
    return true;
}

std::vector<std::filesystem::path> FileSystem::listDirectories(const std::filesystem::path& path)
{
    std::vector<std::filesystem::path> retVal = IOResource::listDirectories(path);

    if (retVal.empty())
    {
        std::error_code ec;
        std::filesystem::directory_iterator it(path, ec);

        if (ec)
        {
            LogW << "List directories: " << path << " " << ec.message() << std::endl;
            return retVal;
        }

        for (const auto& dir : it)
        {
            if (dir.is_directory())
            {
                retVal.push_back(dir.path().filename());
            }
        }
    }
    return retVal;
}

std::filesystem::path FileSystem::getCurrentDirectory()
{
    std::error_code ec;
    return std::filesystem::current_path(ec);
}

bool FileSystem::setCurrentDirectory(const std::filesystem::path& path)
{
    std::error_code ec;
    std::filesystem::current_path(path, ec);

    return !ec;
}

void FileSystem::removeDirectory(const std::filesystem::path& path)
{
    std::error_code ec;
    std::filesystem::remove_all(path, ec);

    if (ec)
    {
        LogE << "unable to remove directory " << path << ": error code " << ec.value() << " " << ec.message() << std::endl;
    }
}

std::filesystem::path FileSystem::getRelativePath(const std::filesystem::path& path, const std::filesystem::path& root)
{
    std::error_code ec;
    return std::filesystem::relative(path, root, ec);
}

std::filesystem::path FileSystem::openFileDialogue(const std::filesystem::path& defaultDir, const std::string& filter, bool selectMultiple)
{
#ifdef __ANDROID__
    Logger::log("File Dialogues are not supported", Logger::Type::Error);
    return {};
#else
    
#ifdef SDL_DIALOGUES
    FileDialogueCallbackResult result;
    const auto callback = [](void* resultData, const char* const* filelist, int filter)
        {
            auto& retVal = *reinterpret_cast<FileDialogueCallbackResult*>(resultData);
            if (filelist == nullptr)
            {
                //error
                LogE << SDL_GetError() << std::endl;
            }
            else if (*filelist)
            {
                std::string f = filelist[0];
                filelist++;

                while (*filelist)
                {
                    f += "|" + std::string(*filelist);
                    filelist++;
                }

                retVal.result = f;
            }

            retVal.hasResult = true;
        };

    const auto filters = parseFileFilterSDL(filter);
    std::vector<SDL_DialogFileFilter> filterlist;
    for (const auto& [desc, type] : filters)
    {
        filterlist.emplace_back(desc.c_str(), type.c_str());
    }

#ifdef _WIN32
    std::string platformPath = reinterpret_cast<const char*>(defaultDir.u8string().c_str());
    std::replace(platformPath.begin(), platformPath.end(), '/', '\\');

    SDL_ShowOpenFileDialog(callback, &result, App::getWindow(), filterlist.data(),
        static_cast<std::int32_t>(filterlist.size()), platformPath.c_str(), selectMultiple);
#else
    SDL_ShowOpenFileDialog(callback, &result, App::getWindow(), filterlist.data(), 
        static_cast<std::int32_t>(filterlist.size()), U8PATH_CAST(defaultDir), selectMultiple);
#endif

    //this needs to be done for the dialogue to display
    SDL_Event e = {};
    while (!result.hasResult)
    {
        //TODO is this healthy?
        while (SDL_PollEvent(&e));
        std::this_thread::sleep_for(ThreadSleepTime);
    }

    return result.result;

#else
    //filter is comma delimited list
    const auto filters = parseFileFilter(filter);
    std::vector<const char*> filterArray;
    for (const auto& str : filters)
    {
        filterArray.push_back(str.c_str());
    }    
    //auto temp = defaultDir;
    //temp.make_preferred();
    const auto path = tinyfd_openFileDialog("Open File", U8PATH_CAST(defaultDir), static_cast<std::int32_t>(filterArray.size()), filterArray.data(), nullptr, selectMultiple ? 1 : 0);

    return path ? path : std::filesystem::path();
#endif
#endif //__ANDROID__
}

std::future<std::vector<std::filesystem::path>> FileSystem::openFileDialogueAsync(const std::filesystem::path& defaultDir, const std::string& filter, bool selectMultiple)
{
    assert(false); //not implemented!
    return {};
}

std::filesystem::path FileSystem::openFolderDialogue(const std::filesystem::path& defPath)
{
#ifdef __ANDROID__
    Logger::log("File Dialogues are not supported", Logger::Type::Error);
    return {};
#else
#ifdef SDL_DIALOGUES
    FileDialogueCallbackResult result;
    const auto callback = [](void* resultData, const char* const* filelist, int filter)
        {
            auto& retVal = *reinterpret_cast<FileDialogueCallbackResult*>(resultData);
            if (filelist == nullptr)
            {
                //error
                LogE << SDL_GetError() << std::endl;
            }
            else if (*filelist)
            {
                std::string f = filelist[0];
                filelist++;

                while (*filelist)
                {
                    f += "|" + std::string(*filelist);
                    filelist++;
                }

                retVal.result = f;
            }

            retVal.hasResult = true;
        };


    //hmmm SDL very specifically wants correct file path separators for the
    //current platform AND a trailing separator. Let's hope the replace doesn't
    //mangle the utf8 encoding...
    std::string platformPath = reinterpret_cast<const char*>(defPath.u8string().c_str());
#ifdef _WIN32
    std::replace(platformPath.begin(), platformPath.end(), '/', '\\');
    platformPath += "\\";
#else
    platformPath += "/";
#endif
    SDL_ShowOpenFolderDialog(callback, &result, App::getWindow(), /*U8PATH_CAST(defPath)*/platformPath.c_str(), false);

    SDL_Event e = {};
    while (!result.hasResult)
    {
        //TODO is this healthy?
        while (SDL_PollEvent(&e));
        std::this_thread::sleep_for(ThreadSleepTime);
    }

    return result.result;
#else
    const auto path = tinyfd_selectFolderDialog("Select Folder", U8PATH_CAST(defPath));
    return path ? path : std::filesystem::path();
#endif
#endif //__ANDROID__
}

std::filesystem::path FileSystem::saveFileDialogue(const std::filesystem::path& defaultDir, const std::string& filter)
#ifdef SDL_DIALOGUES
{
    FileDialogueCallbackResult result;

    const auto callback = [](void* resultData, const char* const* filelist, int filter)
        {
            auto& retVal = *reinterpret_cast<FileDialogueCallbackResult*>(resultData);
            if (filelist == nullptr)
            {
                //error
                LogE << SDL_GetError() << std::endl;
            }
            else if (*filelist)
            {
                retVal.result = filelist[0];
            }

            retVal.hasResult = true;
        };

    const auto filters = parseFileFilterSDL(filter);
    std::vector<SDL_DialogFileFilter> filterlist;
    for (const auto& [desc, type] : filters)
    {
        filterlist.emplace_back(desc.c_str(), type.c_str());
    }

    SDL_ShowSaveFileDialog(callback, &result, App::getWindow(), filterlist.data(), static_cast<std::int32_t>(filterlist.size()), U8PATH_CAST(defaultDir));

    //this needs to be done for the dialogue to display
    SDL_Event e = {};
    while (!result.hasResult)
    {
        //TODO is this healthy?
        while (SDL_PollEvent(&e));
        std::this_thread::sleep_for(ThreadSleepTime);
    }

    return result.result;
}
#else
{
#ifdef __ANDROID__
    Logger::log("File Dialogues are not supported", Logger::Type::Error);
    return {};
#else
    //filter is comma delimited list
    const auto filters = parseFileFilter(filter);

    std::vector<const char*> filterArray;
    for (const auto& str : filters)
    {
        filterArray.push_back(str.c_str());
    }

    const auto path = tinyfd_saveFileDialog("Save File", U8PATH_CAST(defaultDir), static_cast<int>(filterArray.size()), filterArray.data(), nullptr);

    return path ? path : std::filesystem::path();
#endif //__ANDROID__
}
#endif

std::filesystem::path FileSystem::getResourcePath()
{
#ifdef __APPLE__
    //ugh - cwd when using bundles is a pain, so at least add some
    //checks to make sure we're not concatinating an existing part of the path
    
    //TODO this will throw if the resource dir path contains characters which need utf8 conversion
    auto rpath = SDL_GetBasePath(); ;// resourcePath();
    if (m_resourceDirectory.string().find(rpath) == std::string::npos)
    {
        return rpath / m_resourceDirectory;
    }

    return m_resourceDirectory;
#endif
    return m_resourceDirectory;
}

void FileSystem::setResourceDirectory(const std::filesystem::path& path)
{
    m_resourceDirectory = path;
    //std::replace(m_resourceDirectory.begin(), m_resourceDirectory.end(), '\\','/');

    //if (!path.empty())
    //{
    //    //strip preceeding slashes
    //    if(m_resourceDirectory[0] == '/')
    //    {
    //        m_resourceDirectory = m_resourceDirectory.substr(1);
    //    }

    //    //and add post slashes if missing
    //    if (m_resourceDirectory.back() != '/')
    //    {
    //        m_resourceDirectory.push_back('/');
    //    }
    //}

    LogI << "Resource directory set to " << m_resourceDirectory << std::endl;
}

DialogueResult FileSystem::showMessageBox(const std::string& title, const std::string& message, ButtonType buttonType, IconType iconType)
{
    SDL_MessageBoxData data = {};
    data.window = App::getWindow();
    data.title = title.c_str();
    data.message = message.c_str();
    data.flags = SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;

    std::array<SDL_MessageBoxButtonData, 3u> buttons = {};
    std::array<DialogueResult, 3u> results = {};
    data.buttons = buttons.data();
    data.colorScheme = nullptr;

    for (auto i = 0; i < 3; ++i)
    {
        buttons[i].buttonID = i;
    }

    switch (buttonType)
    {
    default:
    case ButtonType::OK:
        data.numbuttons = 1;
        buttons[0].text = "OK";
        results[0] = DialogueResult::Yes;
        break;
    case ButtonType::OKCancel:
        data.numbuttons = 2;
        buttons[0].text = "OK";
        buttons[1].text = "Cancel";
        results[0] = DialogueResult::Yes;
        results[1] = DialogueResult::Cancel;
        break;
    case ButtonType::YesNo:
        data.numbuttons = 2;
        buttons[0].text = "Yes";
        buttons[1].text = "No";
        results[0] = DialogueResult::Yes;
        results[1] = DialogueResult::No;
        break;
    case ButtonType::YesNoCancel:
        data.numbuttons = 3;
        buttons[0].text = "Yes";
        buttons[1].text = "No";
        buttons[2].text = "Cancel";
        results[0] = DialogueResult::Yes;
        results[1] = DialogueResult::No;
        results[2] = DialogueResult::Cancel;
        break;
    }

    std::string icon;
    switch (iconType)
    {
    default:
    case IconType::Error:
        data.flags |= SDL_MESSAGEBOX_ERROR;
        break;
    case IconType::Info:
    case IconType::Question:
        //hmm no question type in SDL
        data.flags |= SDL_MESSAGEBOX_INFORMATION;
        break;
    case IconType::Warning:
        data.flags |= SDL_MESSAGEBOX_WARNING;
        break;
    }

    //hmm horrible hack to stop the message box getting
    //stuck behind the window while the message is open
    //TODO preseumably this should actually pump the
    //message queue like the other dialogues but the box
    //isn't async...
    bool restoreWindow = false;
    if (App::getWindow().isFullscreen())
    {
        SDL_SetWindowFullscreen(App::getWindow(), false);
        SDL_GL_SwapWindow(App::getWindow());
        restoreWindow = true;
    }

    std::int32_t resultID = -1;
    if (SDL_ShowMessageBox(&data, &resultID))
    {
        if (restoreWindow)
        {
            SDL_SetWindowFullscreen(App::getWindow(), true);
        }
        return results[resultID];
    }

    LogE << "Message Box: " << SDL_GetError() << std::endl;
    return DialogueResult::Cancel;
}

void FileSystem::showNotification(const std::string& title, const std::string& message, IconType iconType)
{
    std::string icon;
    switch (iconType)
    {
    default:
    case IconType::Question:
        [[fallthrough]];
    case IconType::Info:
        icon = "info";
        break;
    case IconType::Error:
        icon = "error";
        break;
    case IconType::Warning:
        icon = "warning";
        break;
    }

#ifdef SDL_DIALOGUES
#if SDL_VERSIONNUM_MINOR >= 6
    SDL_ShowNotification(title.c_str(), message.c_str());
#else
    tinyfd_notifyPopup(title.c_str(), message.c_str(), icon.c_str());
#endif
#else
    tinyfd_notifyPopup(title.c_str(), message.c_str(), icon.c_str());
#endif
}

bool FileSystem::addFilesToArchive(const std::vector<std::pair<std::filesystem::path, std::filesystem::path>>& fileList, const std::filesystem::path& archive, bool appendToArchive)
{
    if (!appendToArchive
        && fileExists(archive))
    {
        std::error_code ec;
        std::filesystem::remove(archive, ec);

        if (ec)
        {
            LogE << "Failed to remove exisitng archive: " << ec.message() << std::endl;
            return false;
        }
    }

    return doArchive(fileList, archive);
}

std::future<bool> FileSystem::addFilesToArchiveAsync(const std::vector<std::pair<std::filesystem::path, std::filesystem::path>>& fileList, 
                                                    const std::filesystem::path& archive, bool appendToArchive, const std::function<void(float)>& callback)
{
    if (!appendToArchive
        && fileExists(archive))
    {
        std::error_code ec;
        std::filesystem::remove(archive, ec);

        if (ec)
        {
            LogE << "Failed to remove exisitng archive: " << ec.message() << std::endl;
            
            static const auto Fallback = []() {return false; };            
            return std::async(Fallback);
        }
    }

    return std::async(std::launch::async, doArchive, fileList, archive, callback);
    //return result;
}

//private
std::filesystem::path FileSystem::m_resourceDirectory = std::filesystem::path();
