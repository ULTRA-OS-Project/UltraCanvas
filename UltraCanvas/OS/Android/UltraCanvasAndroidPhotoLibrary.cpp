// OS/Android/UltraCanvasAndroidPhotoLibrary.cpp
// The phone's gallery for UltraCanvasPhotoLibrary: calls PhotoLibrary.java
// through the activity, and brings its answers back to the UI thread.
//
// The Java side does the work on threads of its own, so nothing here attaches
// a thread to the Java machine: the answers arrive on Java's threads with an
// environment of theirs, are read there, and are posted.
// Version: 1.1.0 - Perform
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

// The public headers first, as in UltraCanvasAndroidPermissions.cpp.
#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasPhotoLibrary.h"
#include "UltraCanvasAndroidApplication.h"
#include "UltraCanvasAndroidJni.h"
#include "UltraCanvasDebug.h"

#include <jni.h>

#include <algorithm>
#include <cstdlib>
#include <map>
#include <mutex>
#include <utility>

namespace UltraCanvas {
namespace AndroidPhotos {

    // What an answer carries; each request uses its own part.
    struct Reply {
        int number = 0;                         // the access, or 1 for a thumbnail made
        std::string text;                       // a file's path
        std::vector<PhotoLibraryItem> items;    // the listing
    };
    using Handler = std::function<void(Reply)>;

    // Requests waiting for their answer, by id. Java's threads take from it.
    std::mutex g_mutex;
    std::map<int, Handler> g_pending;
    int g_nextRequestId = 1;
    // The libraries open now, told of changes. UI thread only.
    std::vector<UltraCanvasPhotoLibrary*> g_open;

    int Remember(Handler handler) {
        std::lock_guard<std::mutex> lock(g_mutex);
        const int id = g_nextRequestId++;
        g_pending[id] = std::move(handler);
        return id;
    }

    Handler Take(int requestId) {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_pending.find(requestId);
        if (it == g_pending.end()) return nullptr;
        Handler handler = std::move(it->second);
        g_pending.erase(it);
        return handler;
    }

    void Post(std::function<void()> task) {
        if (auto* app = UltraCanvasAndroidApplication::GetInstance()) app->PostToUIThread(std::move(task));
    }

    void Answer(int requestId, Reply reply) {
        Handler handler = Take(requestId);
        if (!handler) return;
        Post([handler = std::move(handler), reply = std::move(reply)]() mutable { handler(std::move(reply)); });
    }

    // One call into PhotoLibrary.java: its object from the activity, the
    // method looked up, the references given back at the end. Glue thread.
    class Call {
    public:
        Call(const char* method, const char* signature) : name_(method) {
            env_ = AndroidJni::GetEnv();
            jobject activity = AndroidJni::GetActivity();
            if (!env_ || !activity) return;
            jclass activityClass = env_->GetObjectClass(activity);
            jmethodID get = env_->GetMethodID(activityClass, "getPhotoLibrary",
                                              "()Lorg/ultraos/ultracanvas/PhotoLibrary;");
            env_->DeleteLocalRef(activityClass);
            if (env_->ExceptionCheck()) {
                env_->ExceptionClear();   // a plain NativeActivity
                debugOutput << "UltraCanvas Android: no photo library without UltraCanvasActivity" << std::endl;
                return;
            }
            object_ = env_->CallObjectMethod(activity, get);
            if (AndroidJni::ClearException(env_, "getPhotoLibrary") || !object_) return;
            jclass cls = env_->GetObjectClass(object_);
            method_ = env_->GetMethodID(cls, method, signature);
            env_->DeleteLocalRef(cls);
            if (AndroidJni::ClearException(env_, method)) method_ = nullptr;
        }
        ~Call() {
            for (jstring text : strings_) env_->DeleteLocalRef(text);
            if (object_) env_->DeleteLocalRef(object_);
        }
        Call(const Call&) = delete;
        Call& operator=(const Call&) = delete;

        bool Ready() const { return object_ && method_; }
        jstring Text(const std::string& utf8) {
            strings_.push_back(AndroidJni::ToJString(env_, utf8));
            return strings_.back();
        }
        template <class... Args> bool CallVoid(Args... args) {
            if (!Ready()) return false;
            env_->CallVoidMethod(object_, method_, args...);
            return !AndroidJni::ClearException(env_, name_);
        }
        int CallInt() {
            if (!Ready()) return 0;
            const jint value = env_->CallIntMethod(object_, method_);
            return AndroidJni::ClearException(env_, name_) ? 0 : static_cast<int>(value);
        }
        template <class... Args> bool CallBool(Args... args) {
            if (!Ready()) return false;
            const jboolean value = env_->CallBooleanMethod(object_, method_, args...);
            return !AndroidJni::ClearException(env_, name_) && value == JNI_TRUE;
        }

    private:
        const char* name_;
        JNIEnv* env_ = nullptr;
        jobject object_ = nullptr;
        jmethodID method_ = nullptr;
        std::vector<jstring> strings_;
    };

    class AndroidPhotoLibrary : public UltraCanvasPhotoLibrary {
    public:
        AndroidPhotoLibrary() {
            g_open.push_back(this);
            Call("watch", "()V").CallVoid();
        }
        ~AndroidPhotoLibrary() override {
            *alive_ = false;
            g_open.erase(std::remove(g_open.begin(), g_open.end(), this), g_open.end());
        }

        PhotoLibraryAccess GetAccess() override {
            return static_cast<PhotoLibraryAccess>(Call("getAccess", "()I").CallInt());
        }

        void RequestAccess(std::function<void(PhotoLibraryAccess)> onAnswer) override {
            const int id = Expect([onAnswer = std::move(onAnswer)](Reply reply) {
                if (onAnswer) onAnswer(static_cast<PhotoLibraryAccess>(reply.number));
            });
            if (!Call("requestAccess", "(I)V").CallVoid(static_cast<jint>(id))) Answer(id, {});
        }

        bool OpenAccessSettings() override { return Call("openAccessSettings", "()Z").CallBool(); }

        void ListItems(std::function<void(std::vector<PhotoLibraryItem>)> onListed) override {
            const int id = Expect([onListed = std::move(onListed)](Reply reply) {
                if (onListed) onListed(std::move(reply.items));
            });
            if (!Call("listItems", "(I)V").CallVoid(static_cast<jint>(id))) Answer(id, {});
        }

        void RequestThumbnail(const PhotoLibraryItem& item, int side, const std::string& outputPath,
                              std::function<void(bool)> onDone) override {
            const int id = Expect([onDone = std::move(onDone)](Reply reply) {
                if (onDone) onDone(reply.number != 0);
            });
            Call call("requestThumbnail", "(IJZILjava/lang/String;)V");
            if (!call.Ready() || !call.CallVoid(static_cast<jint>(id), IdOf(item),
                                            static_cast<jboolean>(item.isVideo ? JNI_TRUE : JNI_FALSE),
                                            static_cast<jint>(side), call.Text(outputPath)))
                Answer(id, {});
        }

        void RequestFile(const PhotoLibraryItem& item, const std::string& cacheFolder,
                         std::function<void(std::string)> onReady) override {
            const int id = Expect([onReady = std::move(onReady)](Reply reply) {
                if (onReady) onReady(std::move(reply.text));
            });
            Call call("requestFile", "(IJZLjava/lang/String;)V");
            if (!call.Ready() || !call.CallVoid(static_cast<jint>(id), IdOf(item),
                                            static_cast<jboolean>(item.isVideo ? JNI_TRUE : JNI_FALSE),
                                            call.Text(cacheFolder)))
                Answer(id, {});
        }

        bool CanPerform(PhotoLibraryAction action) const override {
            return Call("canPerform", "(I)Z").CallBool(static_cast<jint>(action));
        }

        void Perform(PhotoLibraryAction action, const std::vector<PhotoLibraryItem>& items,
                     std::function<void(PhotoLibraryResult)> onDone) override {
            const int id = Expect([onDone = std::move(onDone)](Reply reply) {
                if (onDone) onDone(static_cast<PhotoLibraryResult>(reply.number));
            });
            Reply none;   // Failed
            if (items.size() > MostPhotoLibraryItems(action)) {
                none.number = static_cast<int>(PhotoLibraryResult::TooMany);
                Answer(id, std::move(none));
                return;
            }
            // One string, as the listing comes in one: "i12,v7" for the
            // image 12 and the video 7.
            std::string list;
            for (const PhotoLibraryItem& item : items)
                list += (list.empty() ? "" : ",") + std::string(item.isVideo ? "v" : "i") + std::to_string(IdOf(item));
            Call call("perform", "(IILjava/lang/String;)V");
            if (list.empty() || !call.Ready() ||
                !call.CallVoid(static_cast<jint>(id), static_cast<jint>(action), call.Text(list)))
                Answer(id, std::move(none));
        }

    private:
        static jlong IdOf(const PhotoLibraryItem& item) {
            return static_cast<jlong>(std::strtoll(item.id.c_str(), nullptr, 10));
        }
        // An answer that finds the library gone is dropped.
        int Expect(Handler handler) {
            return Remember([alive = alive_, handler = std::move(handler)](Reply reply) {
                if (*alive) handler(std::move(reply));
            });
        }
        std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);   // UI thread only
    };

} // namespace AndroidPhotos

    std::unique_ptr<UltraCanvasPhotoLibrary> UltraCanvasPhotoLibrary::Open(const PhotoLibraryOptions&) {
        return std::make_unique<AndroidPhotos::AndroidPhotoLibrary>();
    }

} // namespace UltraCanvas

// ===== PhotoLibrary.java's ANSWERS =====
// On Java's threads.

extern "C" JNIEXPORT void JNICALL
Java_org_ultraos_ultracanvas_PhotoLibrary_nativeOnAccess(JNIEnv*, jclass, jint requestId, jint access) {
    UltraCanvas::AndroidPhotos::Reply reply;
    reply.number = static_cast<int>(access);
    UltraCanvas::AndroidPhotos::Answer(static_cast<int>(requestId), std::move(reply));
}

extern "C" JNIEXPORT void JNICALL
Java_org_ultraos_ultracanvas_PhotoLibrary_nativeOnListed(JNIEnv* env, jclass, jint requestId, jstring listing) {
    // Read and sorted here, off the UI thread: tens of thousands of lines.
    UltraCanvas::AndroidPhotos::Reply reply;
    reply.items = UltraCanvas::PhotoLibraryDetail::ParseListing(UltraCanvas::AndroidJni::ToStdString(env, listing));
    UltraCanvas::PhotoLibraryDetail::SortNewestFirst(reply.items);
    UltraCanvas::AndroidPhotos::Answer(static_cast<int>(requestId), std::move(reply));
}

extern "C" JNIEXPORT void JNICALL
Java_org_ultraos_ultracanvas_PhotoLibrary_nativeOnThumbnail(JNIEnv*, jclass, jint requestId, jboolean ok) {
    UltraCanvas::AndroidPhotos::Reply reply;
    reply.number = ok == JNI_TRUE ? 1 : 0;
    UltraCanvas::AndroidPhotos::Answer(static_cast<int>(requestId), std::move(reply));
}

extern "C" JNIEXPORT void JNICALL
Java_org_ultraos_ultracanvas_PhotoLibrary_nativeOnPerformed(JNIEnv*, jclass, jint requestId, jint result) {
    UltraCanvas::AndroidPhotos::Reply reply;
    reply.number = static_cast<int>(result);
    UltraCanvas::AndroidPhotos::Answer(static_cast<int>(requestId), std::move(reply));
}

extern "C" JNIEXPORT void JNICALL
Java_org_ultraos_ultracanvas_PhotoLibrary_nativeOnFile(JNIEnv* env, jclass, jint requestId, jstring path) {
    UltraCanvas::AndroidPhotos::Reply reply;
    reply.text = UltraCanvas::AndroidJni::ToStdString(env, path);
    UltraCanvas::AndroidPhotos::Answer(static_cast<int>(requestId), std::move(reply));
}

extern "C" JNIEXPORT void JNICALL
Java_org_ultraos_ultracanvas_PhotoLibrary_nativeOnChanged(JNIEnv*, jclass) {
    UltraCanvas::AndroidPhotos::Post([]() {
        // A copy: a listener may open or close a library.
        const auto told = UltraCanvas::AndroidPhotos::g_open;
        for (UltraCanvas::UltraCanvasPhotoLibrary* library : told) {
            const auto& open = UltraCanvas::AndroidPhotos::g_open;
            if (std::find(open.begin(), open.end(), library) == open.end()) continue;
            if (library->onChanged) library->onChanged();
        }
    });
}
