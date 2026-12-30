// SPDX-License-Identifier: Apache-2.0
// Manual file volumes only. No shell, sudo, arbitrary device or privileged helper.
#include "SessionMount.h"
#include "Core/CoreException.h"
#include <gio/gio.h>
#include <gio/gunixfdlist.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <fstream>
#include <map>
#include <mutex>
#include <set>

namespace VeraCrypt {
namespace SessionMount {
namespace {
const char service[] = "org.freedesktop.UDisks2";
const char root[] = "/org/freedesktop/UDisks2";
const char manager[] = "/org/freedesktop/UDisks2/Manager";
const char prefix[] = "/org/freedesktop/UDisks2/block_devices/";
using Variant = shared_ptr<GVariant>;
Variant take(GVariant *p) { return p ? Variant(p, g_variant_unref) : Variant(); }
[[noreturn]] void fail(const string &message) {
    throw ExecutedProcessFailed(SRC_POS, "UDisks2", 1, message);
}
[[noreturn]] void dbError(const string &stage, GError *error) {
    string msg = error ? error->message : "D-Bus error";
    if (error) g_error_free(error);
    fail("UDisks2 (" + stage + ") — " + msg);
}

// Every method is non-interactive. Denials are final, including on remote seats.
GVariant *opts(bool ro=false, bool loop=false, bool mount=false) {
    GVariantBuilder b;
    g_variant_builder_init(&b, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&b,"{sv}","auth.no_user_interaction",g_variant_new_boolean(TRUE));
    if (ro && !mount) g_variant_builder_add(&b,"{sv}","read-only",g_variant_new_boolean(TRUE));
    if (loop) g_variant_builder_add(&b,"{sv}","no-part-scan",g_variant_new_boolean(TRUE));
    if (mount) g_variant_builder_add(&b,"{sv}","options",
        g_variant_new_string(ro ? "ro,nodev,nosuid,noexec" : "rw,nodev,nosuid,noexec"));
    return g_variant_builder_end(&b);
}

struct AlreadyMounted {};
struct Bus {
    shared_ptr<GDBusConnection> conn;
    Bus() {
        GError *e=nullptr;
        auto p=g_bus_get_sync(G_BUS_TYPE_SYSTEM,nullptr,&e);
        if (!p) dbError("system bus",e);
        conn.reset(p,g_object_unref);
    }
    Variant call(const string &path, const string &iface, const char *method,
                 GVariant *args=nullptr, GUnixFDList *fds=nullptr) {
        GError *e=nullptr;
        string type=iface=="ObjectManager" ? "org.freedesktop.DBus.ObjectManager" : string(service)+"."+iface;
        auto reply=g_dbus_connection_call_with_unix_fd_list_sync(conn.get(), service,
            path.c_str(),type.c_str(),method,args,nullptr,G_DBUS_CALL_FLAGS_NONE,
            120000,fds,nullptr,nullptr,&e);
        if (!reply && e && iface=="Filesystem" && !strcmp(method,"Mount")) {
            gchar *remote=g_dbus_error_get_remote_error(e);
            bool already=g_strcmp0(remote,"org.freedesktop.UDisks2.Error.AlreadyMounted")==0;
            g_free(remote);
            if (already) {
                g_error_free(e);
                throw AlreadyMounted();
            }
        }
        if (!reply) dbError(method,e);
        return take(reply);
    }
};
string value(Variant result) {
    auto item=take(g_variant_get_child_value(result.get(),0));
    return g_variant_get_string(item.get(),nullptr);
}
Variant field(Variant dict, const char *key) {
    return dict ? take(g_variant_lookup_value(dict.get(),key,nullptr)) : Variant();
}
string prop(Variant dict,const char *key) {
    auto v=field(dict,key);
    if (!v) return "";
    if (g_variant_is_of_type(v.get(),G_VARIANT_TYPE_BYTESTRING))
        return g_variant_get_bytestring(v.get());
    return g_variant_get_string(v.get(),nullptr);
}
bool flag(Variant dict,const char *key) {
    auto v=field(dict,key);
    return v && g_variant_get_boolean(v.get());
}
struct Device {
    string path;
    Variant block,loop,enc,fs;
    bool mine() const {
        auto uid=field(loop,"SetupByUID");
        return uid && g_variant_get_uint32(uid.get())==getuid() && getuid()!=0;
    }
    string file() const { return prop(loop,"BackingFile"); }
    string dev() const { return prop(block,"Device"); }
    string point() const {
        auto pts=field(fs,"MountPoints");
        if (!pts || !g_variant_n_children(pts.get())) return "";
        return g_variant_get_bytestring(take(g_variant_get_child_value(pts.get(),0)).get());
    }
};
using Devices = std::map<string,Device>;
Devices scan(Bus &b) {
    auto reply=b.call(root,"ObjectManager","GetManagedObjects");
    auto all=take(g_variant_get_child_value(reply.get(),0));
    Devices out;
    GVariantIter it;
    g_variant_iter_init(&it,all.get());
    const gchar *path;
    GVariant *props;
    while(g_variant_iter_next(&it,"{&o@a{sa{sv}}}",&path,&props)) {
        auto p=take(props);
        if (!g_str_has_prefix(path,prefix)) continue;
        out.emplace(path, Device{path, field(p,"org.freedesktop.UDisks2.Block"),
            field(p,"org.freedesktop.UDisks2.Loop"),field(p,"org.freedesktop.UDisks2.Encrypted"),
            field(p,"org.freedesktop.UDisks2.Filesystem")});
    }
    return out;
}
Device clearFor(const Devices &all,const string &loop) {
    for (const auto &entry:all)
        if (prop(entry.second.block,"CryptoBackingDevice")==loop) return entry.second;
    return {};
}
bool same(const string &a,const string &b) {
    struct stat x,y;
    return a==b || (!stat(a.c_str(),&x) && !stat(b.c_str(),&y) &&
        x.st_dev==y.st_dev && x.st_ino==y.st_ino);
}
string sequence(const Device &loop) {
    const string dev=loop.dev();
    if (dev.compare(0,9,"/dev/loop")!=0 || dev.find_first_not_of("0123456789",9)!=string::npos) return "";
    std::ifstream in("/sys/class/block/"+dev.substr(5)+"/diskseq");
    string s;
    in>>s;
    return s;
}

// Slot and identity only. No password, other secrets or paths in the state file.
// Revalidate the live mapping and the kernel disk sequence on every operation.
string marker(const Device &loop) {
    const string seq=sequence(loop);
    if (seq.empty()) return "";
    return string(g_get_user_runtime_dir())+"/hcdesk-loop-"+loop.dev().substr(9)+"-"+seq;
}
unsigned slotFor(const Device &loop) {
    unsigned n=0;
    std::ifstream in(marker(loop));
    if (!(in>>n) || n>64) return 0;
    return n;
}
// A desktop volume monitor can race Unlock() and mount the new filesystem
// before the client gets the reply. Never act on a different loop generation,
// a pre-existing volume, a mount outside the user's media directory or a
// different cleartext device. Keep our normal mount restrictions.
string mountFresh(Bus &b, const Device &loop, const string &name, const Device &clear,
                  unsigned slot, bool ro) {
    auto request=[&]() {
        return value(b.call(clear.path,"Filesystem","Mount",
            g_variant_new("(@a{sv})",opts(ro,false,true))));
    };
    if (clear.point().empty()) {
        try { return request(); }
        catch (const AlreadyMounted &) {} // Re-read and validate below.
    }
    auto devices=scan(b);
    auto live=devices[loop.path];
    auto child=devices[clear.path];
    const string point=child.point();
    auto points=field(child.fs,"MountPoints");
    const string media=string("/run/media/")+g_get_user_name()+"/";
    struct stat dev,dir;
    struct statvfs flags;
    if (!live.mine() || marker(live)!=name || live.file()!=loop.file() ||
        slotFor(live)!=slot || flag(live.block,"ReadOnly")!=ro ||
        prop(child.block,"CryptoBackingDevice")!=loop.path ||
        child.dev()!=clear.dev() || !points || g_variant_n_children(points.get())!=1 ||
        point.compare(0,media.size(),media)!=0 || point.find('/',media.size())!=string::npos ||
        stat(child.dev().c_str(),&dev) || !S_ISBLK(dev.st_mode) ||
        lstat(point.c_str(),&dir) || !S_ISDIR(dir.st_mode) || dir.st_dev!=dev.st_rdev ||
        statvfs(point.c_str(),&flags))
        fail("Не удалось подтвердить точку подключения рабочего стола.");
    const unsigned long required=ST_NOSUID|ST_NODEV|ST_NOEXEC;
    if ((flags.f_flag & required)==required && bool(flags.f_flag & ST_RDONLY)==ro)
        return point;
    // Never force an unmount. If a file is already busy, leave it accessible
    // to the owner and report the failure to the application.
    b.call(clear.path,"Filesystem","Unmount",g_variant_new("(@a{sv})",opts()));
    devices=scan(b);
    live=devices[loop.path];
    child=devices[clear.path];
    if (!live.mine() || marker(live)!=name || live.file()!=loop.file() ||
        slotFor(live)!=slot || prop(child.block,"CryptoBackingDevice")!=loop.path ||
        child.dev()!=clear.dev() || !child.fs || !child.point().empty())
        fail("Устройство изменилось во время подключения.");
    try { return request(); }
    catch (const AlreadyMounted &) { fail("Рабочий стол повторно подключил том."); }
}
std::mutex metadataMutex;
std::map<string,shared_ptr<VolumeInfo>> metadata;
shared_ptr<VolumeInfo> describe(const Device &loop,const Device &clear,unsigned slot) {
    string name=marker(loop);
    std::lock_guard<std::mutex> lock(metadataMutex);
    shared_ptr<VolumeInfo> v;
    auto it=metadata.find(name);
    if (it!=metadata.end()) v=it->second->Clone();
    else {
        v=make_shared<VolumeInfo>();
        v->EncryptionAlgorithmName=L"TCRYPT";
        v->EncryptionModeName=L"XTS";
        v->Type=VolumeType::Normal;
        auto size=field(clear.block,"Size");
        v->Size=size ? g_variant_get_uint64(size.get()) : 0;
        v->Protection=flag(loop.block,"ReadOnly") ? VolumeProtection::ReadOnly : VolumeProtection::None;
    }
    v->Path=VolumePath(FilePath(loop.file()));
    v->SlotNumber=slot;
    v->LoopDevice=DevicePath(loop.dev());
    v->VirtualDevice=DevicePath(clear.dev());
    v->MountPoint=DirectoryPath(clear.point());
    v->SerialInstanceNumber=g_ascii_strtoull(sequence(loop).c_str(),nullptr,10);
    v->Discovery=clear.fs ? VolumeInfo::ImageAttached : VolumeInfo::ImageAbsent;
    return v;
}

void release(Bus &b,const Device &expected,const string &name,bool unlockDone,bool unmount) {
    auto check=[&]() {
        auto all=scan(b);
        auto l=all[expected.path];
        if (!l.mine() || name.empty() || marker(l)!=name || l.file()!=expected.file())
            fail("Подключение изменилось. Проверьте состояние тома.");
        return clearFor(all,l.path);
    };
    Device clear=check();
    if (!clear.path.empty()) {
        if (!unlockDone) fail("Том уже используется.");
        if (!clear.point().empty()) {
            if (!unmount) fail("Том смонтирован другим процессом. Закройте его вручную.");
            b.call(clear.path,"Filesystem","Unmount",g_variant_new("(@a{sv})",opts()));
        }
        clear=check();
        if (!clear.path.empty())
            b.call(expected.path,"Encrypted","Lock",g_variant_new("(@a{sv})",opts()));
    }
    auto remaining=scan(b)[expected.path];
    if (remaining.loop && remaining.mine() && marker(remaining)==name && remaining.file()==expected.file())
        b.call(expected.path,"Loop","Delete",g_variant_new("(@a{sv})",opts()));
    unlink(name.c_str());
    std::lock_guard<std::mutex> lock(metadataMutex);
    metadata.erase(name);
}
} // anonymous namespace

VolumeDiscoveryResult Discover(const VolumePath &path) {
    Bus b;
    auto all=scan(b);
    VolumeDiscoveryResult result;
    for (const auto &pair:all) {
        const auto &l=pair.second;
        if (!l.mine() || (!path.IsEmpty() && !same(l.file(),string(path)))) continue;
        unsigned n=slotFor(l);
        if (!n) continue;
        auto clear=clearFor(all,l.path);
        result.Volumes.push_back(describe(l,clear,n));
    }
    return result;
}

void Dismount(const VolumeInfo &info) {
    Bus b;
    auto all=scan(b);
    for(const auto &pair:all) {
        const auto &l=pair.second;
        if (!l.mine() || l.dev()!=string(info.LoopDevice) || l.file()!=string(info.Path)
            || slotFor(l)!=info.SlotNumber || !info.SerialInstanceNumber) continue;
        const string name=marker(l);
        if (name.empty() || g_ascii_strtoull(sequence(l).c_str(),nullptr,10)!=info.SerialInstanceNumber)
            fail("Подключение уже изменилось.");
        auto clear=clearFor(all,l.path);
        if (!clear.path.empty() && clear.dev()!=string(info.VirtualDevice))
            fail("Изменилось устройство тома.");
        release(b,l,name,true,true);
        return;
    }
    fail("Не найдено ваше подключение. Обновите список томов.");
}

shared_ptr<VolumeInfo> Mount(const MountOptions &o) {
    if (!o.Path || o.Path->IsEmpty() || o.Path->IsDevice() || o.NoFilesystem ||
        o.PartitionInSystemEncryptionScope || o.Protection==VolumeProtection::HiddenVolumeReadOnly ||
        (o.Keyfiles && !o.Keyfiles->empty()) || o.Pim>0 || o.UseBackupHeaders ||
        !o.FilesystemOptions.empty() || !o.FilesystemType.empty() || o.NoKernelCrypto ||
        (o.MountPoint && !o.MountPoint->IsEmpty()))
        fail("Поддерживаются обычные файлы с паролем, стандартным PIM и автоматическим выбором папки. Скрытые тома и ключевые файлы не поддерживаются.");
    if (!o.Password || o.Password->IsEmpty()) throw PasswordEmpty(SRC_POS);
    const bool ro=o.Protection==VolumeProtection::ReadOnly;
    string file=string(*o.Path);
    int fd=open(file.c_str(), (ro ? O_RDONLY : O_RDWR)|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    if (fd<0) throw SystemException(SRC_POS,wstring(*o.Path));
    auto host=make_shared<File>();
    host->AssignSystemHandle(fd,false);
    struct stat st;
    if (fstat(fd,&st) || !S_ISREG(st.st_mode)) fail("Выберите обычный файл контейнера.");
    if (flock(fd,LOCK_EX|LOCK_NB)) fail("Контейнер уже используется.");
    auto info=make_shared<VolumeInfo>();
    {
        // Verify the ordinary header on the same descriptor passed to the service.
        // In particular, never attach arbitrary images or retry a hidden header.
        Volume volume;
        volume.Open(host,o.Password,0,o.Kdf,{},false,o.Protection,{},0,{},{},VolumeType::Normal);
        if (volume.GetType()!=VolumeType::Normal || volume.IsInSystemEncryptionScope() ||
            volume.IsEncryptionNotCompleted() || volume.GetProtectionType()!=o.Protection)
            fail("Этот тип тома не поддерживается.");
        info->Set(volume);
    }
    SecureBuffer pw(o.Password->Size()+1);
    pw.Zero();
    memcpy(pw.Ptr(),o.Password->DataPtr(),o.Password->Size());
    if (!g_utf8_validate((const char*)pw.Ptr(),o.Password->Size(),nullptr))
        fail("Для UDisks2 требуется пароль UTF-8.");
    // Serialize slot selection across GUI and CLI instances of this account.
    string lockPath=string(g_get_user_runtime_dir())+"/hcdesk.lock";
    auto slotLock=make_shared<File>();
    int lockFd=open(lockPath.c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
    if (lockFd<0) throw SystemException(SRC_POS);
    slotLock->AssignSystemHandle(lockFd,false);
    if (flock(lockFd,LOCK_EX|LOCK_NB)) fail("Дождитесь завершения другого подключения.");
    Bus b;
    auto all=scan(b);
    std::set<unsigned> used;
    for (const auto &p:all) {
        const Device &d=p.second;
        if (d.loop && same(d.file(),file)) throw VolumeAlreadyMounted(SRC_POS);
        if (d.mine()) used.insert(slotFor(d));
    }
    unsigned slot=o.SlotNumber;
    if (!slot) for(slot=1;slot<=64 && used.count(slot);++slot) {}
    if (slot>64 || used.count(slot)) throw VolumeSlotUnavailable(SRC_POS);

    shared_ptr<GUnixFDList> fds(g_unix_fd_list_new(),g_object_unref);
    GError *err=nullptr;
    int index=g_unix_fd_list_append(fds.get(),fd,&err);
    if (index<0) dbError("fd",err);
    string path=value(b.call(manager,"Manager","LoopSetup",
        g_variant_new("(h@a{sv})",index,opts(ro,true)),fds.get()));
    Device l=scan(b)[path];
    if (!l.mine()) fail("Не удалось подтвердить владельца loop.");
    const string name=marker(l);
    bool unlocked=false, mounted=false;
    try {
        if (name.empty()) {
            b.call(path,"Loop","Delete",g_variant_new("(@a{sv})",opts()));
            fail("Ядро не поддерживает diskseq. Нужна РЕД ОС с ядром 6.1.");
        }
        struct stat backing;
        if (stat(l.file().c_str(),&backing) || st.st_ino!=backing.st_ino || st.st_dev!=backing.st_dev)
            fail("Файл контейнера изменился при подключении.");
        if (flag(l.block,"ReadOnly")!=ro) fail("Режим доступа не совпадает.");
        const string type=prop(l.block,"IdType");
        if (!l.enc || (type!="crypto_unknown" && type!="crypto_TCRYPT"))
            fail("UDisks2 не распознал контейнер. После установки пакета перезагрузите ПК и проверьте /etc/udisks2/tcrypt.conf.");
        if (!g_file_set_contents(name.c_str(),std::to_string(slot).c_str(),-1,&err)) dbError("slot",err);
        {
            std::lock_guard<std::mutex> lock(metadataMutex);
            metadata[name]=info;
        }
        string clearPath=value(b.call(path,"Encrypted","Unlock",
            g_variant_new("(s@a{sv})",(const char*)pw.Ptr(),opts(ro))));
        unlocked=true;
        pw.Zero();
        Device clear;
        for (int i=0;i<50;i++) {
            clear=scan(b)[clearPath];
            if (clear.fs && prop(clear.block,"CryptoBackingDevice")==path) break;
            g_usleep(100000);
        }
        if (!clear.fs || prop(clear.block,"CryptoBackingDevice")!=path)
            fail("Не удалось определить файловую систему расшифрованного тома.");
        string point=mountFresh(b,l,name,clear,slot,ro);
        mounted=true;
        auto result=describe(l,clear,slot);
        result->MountPoint=DirectoryPath(point);
        return result;
    } catch (...) {
        if (!name.empty()) release(b,l,name,unlocked,mounted);
        throw;
    }
}
}
}
