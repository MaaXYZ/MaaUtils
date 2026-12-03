#pragma once

#include <filesystem>
#include <mutex>
#include <string>

#ifndef _WIN32
#include <dlfcn.h>
#endif

#define BOOST_DLL_USE_STD_FS 1
#include <boost/dll.hpp>
#include <boost/function.hpp>

#include "MaaUtils/Conf.h"
#include "MaaUtils/Logger.h"

MAA_NS_BEGIN

// Tagged callers share a reference-counted library. Use a Module for each runtime-selected library.
template <typename T>
class LibraryHolder
{
public:
    // Exported functions remain valid for the lifetime of this module.
    class Module
    {
    public:
        explicit Module(const std::filesystem::path& libname)
        {
            std::error_code ec;
            path_ = std::filesystem::canonical(libname, ec);
            if (ec) {
                LogError << "Failed to resolve library path" << VAR(libname) << VAR(ec.message());
                return;
            }
            load_module(module_, path_, boost::dll::load_mode::rtld_now | boost::dll::load_mode::load_with_altered_search_path);
        }

        Module(const Module&) = delete;
        Module& operator=(const Module&) = delete;

        explicit operator bool() const { return module_.is_loaded(); }

        template <typename FuncT>
        FuncT* get_function(const std::string& func_name) const
        {
            auto* func = find_function<FuncT>(module_, func_name, path_);
#ifndef _WIN32
            // dlsym also searches dependencies. Only accept the requested module's own exports.
            if (func) {
                std::error_code ec;
                const auto location = boost::dll::symbol_location_ptr(func, ec);
                if (location != path_) {
                    // A library already loaded under another name has the same handle, even after its file is removed.
                    const auto mode = static_cast<boost::dll::load_mode::type>(RTLD_NOLOAD) | boost::dll::load_mode::search_system_folders;
                    const boost::dll::shared_library owner(location, ec, mode);
                    if (ec || owner != module_) {
                        LogError << "Function is not exported by the requested library" << VAR(func_name) << VAR(path_) << VAR(location);
                        return nullptr;
                    }
                }
            }
#endif
            return func;
        }

    private:
        std::filesystem::path path_;
        boost::dll::shared_library module_;
    };

    virtual ~LibraryHolder();

    static bool load_library(const std::filesystem::path& libname);
    static void unload_library();

    template <typename FuncT>
    static boost::function<FuncT> get_function(const std::string& func_name);

protected:
    LibraryHolder() = default;

private:
    static bool load_module(boost::dll::shared_library& module, const std::filesystem::path& libname, boost::dll::load_mode::type mode)
    {
        LogInfo << "Loading library" << VAR(libname);
        std::error_code ec;
        module.load(libname, ec, mode);
        if (ec) {
            LogError << "Failed to load library" << VAR(libname) << VAR(ec.message());
            return false;
        }
        return true;
    }

    template <typename FuncT>
    static FuncT*
        find_function(const boost::dll::shared_library& module, const std::string& func_name, const std::filesystem::path& libname)
    {
        if (!module.has(func_name)) {
            LogError << "Failed to find exported function" << VAR(func_name) << VAR(libname);
            return nullptr;
        }
        return &module.get<FuncT>(func_name);
    }

    inline static std::filesystem::path libname_;
    inline static std::mutex mutex_;

    inline static size_t ref_count_ = 0;
    inline static boost::dll::shared_library module_;
};

template <typename T>
inline LibraryHolder<T>::~LibraryHolder()
{
    unload_library();
}

template <typename T>
inline bool LibraryHolder<T>::load_library(const std::filesystem::path& libname)
{
    LogFunc << VAR(libname);

    std::unique_lock lock(mutex_);

    if (module_.is_loaded()) {
        if (libname_ != libname) {
            LogError << "Already loaded with different library" << VAR(libname_) << VAR(libname);
            return false;
        }

        ++ref_count_;
        LogDebug << "Already loaded" << VAR(libname) << VAR(ref_count_);

        return true;
    }

    if (!load_module(module_, libname, boost::dll::load_mode::append_decorations | boost::dll::load_mode::search_system_folders)) {
        return false;
    }

    libname_ = libname;
    ++ref_count_;

    return true;
}

template <typename T>
inline void LibraryHolder<T>::unload_library()
{
    std::unique_lock lock(mutex_);
    LogFunc << VAR(libname_);

    if (!module_.is_loaded()) {
        LogDebug << "LibraryHolder already unloaded";
        return;
    }

    if (--ref_count_ > 0) {
        LogDebug << "Still has references" << VAR(ref_count_);
        return;
    }

    LogInfo << "Unloading library" << VAR(libname_);

    module_.unload();
}

template <typename T>
template <typename FuncT>
inline boost::function<FuncT> LibraryHolder<T>::get_function(const std::string& func_name)
{
    LogFunc << VAR(func_name);

    std::unique_lock lock(mutex_);

    if (!module_.is_loaded()) {
        LogError << "LibraryHolder not loaded";
        return {};
    }

    return find_function<FuncT>(module_, func_name, libname_);
}

MAA_NS_END
