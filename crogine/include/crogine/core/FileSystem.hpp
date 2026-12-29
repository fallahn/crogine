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

//static functions for cross platform file handling

#pragma once

#include <crogine/Config.hpp>

#include <filesystem>
#include <functional>
#include <future>
#include <source_location>
#include <string>
#include <vector>

//hack to cast u8 string pointers to regular char pointers used by C
#define U8PATH_CAST(x) reinterpret_cast<const char*>(x.generic_u8string().c_str())

namespace cro
{
    /*!
    \brief Returned from showMessageBox() to indicate
    the results of user input.
    */
    enum class DialogueResult
    {
        Yes, No, Cancel
    };

    /*!
    \brief Utilities for manipulating the current file system
    Where possible these functions try to maintain utf8 file paths
    using std::filesystem - although this isn't true on macOS < 10.15
    As such many of these are just wrapper functions and it's probably
    better to use the default std::filesystem functions eg 
    std::filesystem::path::extension()
    or
    std::filesystem::path::filename()
    */
    class CRO_EXPORT_API FileSystem final
    {
    public:
       
        /*!
        \brief Lists all the files in the given directory.
        First searches mounted directories for the given path then,
        if it is not found, searches the local filesystem
        */
        static std::vector<std::filesystem::path> listFiles(const std::filesystem::path& path, const std::source_location = std::source_location::current());
        
        /*!
        \brief Attempts to return a string containing the file extension
        of a given path, including the period (.)
        */
        static std::filesystem::path getFileExtension(const std::filesystem::path& path);
        
        /*!
        \brief Attempts to return the name of a file at the end of
        a given file path
        */
        static std::filesystem::path getFileName(const std::filesystem::path& path);
        
        /*!
        \brief Attempts to return the path of a given file path without
        the file name, or trailing separator char.
        */
        static std::filesystem::path getFilePath(const std::filesystem::path& path);
        
        /*!
        \brief Returns true if a file exists with the name at the given path
        Note that when calling this from an app running in a macOS bundle
        that the path should be prefixed with a call to getResourcePath() (Maybe.
        I need to check this in the most recent version...)
        This also searches any file systems mounted with physfs. If you know
        you're not going to need to search such filesystems then prefer
        std::filesystem::path::exists() for speed and brevity
        */
        static bool fileExists(const std::filesystem::path& path);
        
        /*!
        \brief Tries to create a directory at the given path
        \returns false if creation fails and attempts to log the reason,
        eg perissions don't allow it, else returns true.
        \param std::filesystem::path path Path to create.
        */
        static bool createDirectory(const std::filesystem::path& path);
        
        /*!
        \brief Attempts to determine if a directory at the given path exists.
        First searches any mounted directories, then the local file system
        if no results are found.
        Note that when calling this from an app running in a macOS bundle
        that the path should be prefixed with a call to getResourcePath()
        \returns true if the directory exists, else false. Attempts to log any
        errors to the console.
        */
        static bool directoryExists(const std::filesystem::path& path);
        
        /*!
        \brief Returns a vector of std::filesystem::path containing the names
        of directories found in the given path.
        This function first searchs any mounted file system then, if no
        results are found, searches the physical file system.
        Note that when calling this from an app running in a macOS bundle
        that the path should be prefixed with a call to getResourcePath()
        */
        static std::vector<std::filesystem::path> listDirectories(const std::filesystem::path& path);
        
        /*!
        \brief Returns the absolute path of the current working directory
        */
        static std::filesystem::path getCurrentDirectory();
        
        /*!
        \brief Sets the current working directory to the given absolute path
        \param path std::filesystem::path containing the path to attempt to set to cwd
        \returns false on failure
        */
        static bool setCurrentDirectory(const std::filesystem::path& path);

        /*!
        \brief Removes the given directory and recursively removes all content
        Equivalent of rm -rf BE WARNED THIS IS A ONE WAY TRIP
        */
        static void removeDirectory(const std::filesystem::path& path);

        /*! 
        \brief Attempts to convert the given absolute path to a path relative to the given root directory
        \param path Absolute path to convert
        \param root Absolute path to root directory to which the result should be relative
        */
        static std::filesystem::path getRelativePath(const std::filesystem::path& path, const std::filesystem::path& root);

        /*!
        \brief Show a native file dialogue to open a file
        Note that this function blocks the thread on which it was called
        until it returns. For asyncronous file dialogues use openFileDialogueAsync()
        \param defaultDir Default path *and file* to open (optional)
        \param filter File extension filter. Use , to separate entries and ; to combine. EG "png;jpg;bmp,ktx;ktx2"
        to create two selection filters: png;jpg;bmp and ktx;ktx2. Use * as a wildcard - "txt;rtf,*"
        \param selectMultiple If true then allows selecting multiple files
        \returns the path selected by the user which is empty if cancelled or concatenated with | if multiple files were selected
        */
        [[nodiscard]]
        static std::filesystem::path openFileDialogue(const std::filesystem::path& defaultDir = std::filesystem::current_path(), const std::string& filter = "", bool selectMultiple = false);

        /*!
        \brief Show a native file dialogue to open a file
        Note that this function returns immediately with a future
        which will contain the result of the dialogue box.
        \param defaultDir Default path *and file* to open (optional)
        \param filter File extension filter in the format "png,jpg,bmp"
        \param selectMultiple If true then allows selecting multiple files
        \returns a future which will contain a vector of paths selected
        by the user, which may be empty ifs empty if the dialogue was cancelled
        */
        [[nodiscard]]
        static std::future<std::vector<std::filesystem::path>> openFileDialogueAsync(const std::filesystem::path& defaultDir = std::filesystem::current_path(), const std::string& filter = "", bool selectMultiple = false);


        /*!
        \brief Show a native file dialogue to open a folder
        \param defaultPath std::filesystem::path containing the default path to browse to
        \returns the path selected by the user which is empty if the user cancelled
        */
        [[nodiscard]]
        static std::filesystem::path openFolderDialogue(const std::filesystem::path& path = std::filesystem::current_path());
        
        /*!
        \brief Show a platform native file dialogue for saving files.
        \param defaultDir Default directory *and file* to save to - optional
        \param filter String containing file extension filter in the format "png,jpg,bmp"
        \returns path containing the selected file path which is empty if the user cancelled
        */
        [[nodiscard]]
        static std::filesystem::path saveFileDialogue(const std::filesystem::path& defaultDir = std::filesystem::current_path(), const std::string& filter = "");

        /*!
        \brief Currently only relevant on macOS when creating an app bundle.
        \returns path to the resource directory
        \see fileExists()
        \see directoryExists()
        \see listDirectories()
        */
        static std::filesystem::path getResourcePath();

        /*!
        \brief Sets the resource directory relative to the working directory.
        When using getResourcePath() this path will be appended to the working directory.
        Used, for example, when setting a sub-directory as a resource directory
        */
        static void setResourceDirectory(const std::filesystem::path& path);

        enum ButtonType
        {
            OK, OKCancel, YesNo, YesNoCancel
        };

        enum IconType
        {
            Info, Warning, Error, Question
        };

        /*!
        \brief Shows a pop up message box to the user.
        Can be used to express an error or ask a question. Please
        note that this is *blocking* until the user has pressed a button
        \param title The title string to display in the message box
        \param message The message string to display in the message box
        \param buttonType Button type to display. Defaults to OK
        \param iconType Type of icon to display. Defaults to Info
        \returns DialogueResult::OK on OK or Yes, DialogueResult::No or DisloagueResult::Cancel
        \see ButtonType, IconType, DialogueResult
        */
        static DialogueResult showMessageBox(const std::string& title, const std::string& message, ButtonType buttonType = ButtonType::OK, IconType iconType = IconType::Info);

        /*!
        \brief Shows a notification in the tray area.
        \param title String containing title
        \param message String containing message to display
        \param iconType Type of icon to display. Defaults to Info
        */
        static void showNotification(const std::string& title, const std::string& message, IconType = IconType::Info);

        /*
        \brief Adds the given list to files to the given zip archive.
        \param fileList A vector of file paths to files on disk which should be added to the archive, and relative paths
        which should be created within the archive - EG c:\temp\myFile.txt, text_files\myFile.txt
        \param archive A std::filesystem::path to the output file
        \param appendToArchive If true then files are appended to an existing archive if possible, else the archive is created
        \returns true on success, else false if there is an error. Errors are printed to the console.
        */
        static bool addFilesToArchive(const std::vector<std::pair<std::filesystem::path, std::filesystem::path>>& fileList, const std::filesystem::path& archive, bool appendToArchive);
        
        /*!
        \brief Asynchronous version of the above, which returns a std::future<bool> that becomes valid once the export is complete.
        Parameters are the same with an extra parameter to provide a progress callback, in the form of std::function<void(float)>
        where the float parameter passed in is the current progress in the range 0-1. This can be used for UI feedback such as a progress bar for example.
        */
        [[nodiscard]]
        static std::future<bool> addFilesToArchiveAsync(const std::vector<std::pair<std::filesystem::path, std::filesystem::path>>& fileList, const std::filesystem::path& archive, bool appendToArchive, const std::function<void(float)>& callback);

    private:
        static std::filesystem::path m_resourceDirectory;

        //static bool doArchive(const std::vector<std::pair<std::filesystem::path, std::filesystem::path>>&, const std::filesystem::path&, const std::function<void(float)> & = {});
    };
}
