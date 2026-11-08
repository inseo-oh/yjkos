#include <kernel/fs/vfs.h>
#include <kernel/io/co.h>
#include <kernel/io/disk.h>
#include <kernel/io/iodev.h>
#include <kernel/lib/diagnostics.h>
#include <kernel/lib/list.h>
#include <kernel/lib/pathreader.h>
#include <kernel/mem/heap.h>
#include <kernel/panic.h>

#include <assert.h>
#include <dirent.h>
#include <errno.h>
#include <kernel/lib/strutil.h>
#include <limits.h>
#include <stddef.h>
#include <sys/types.h>

/******************************************************************************/

/*
 * File descriptor management
 *
 * XXX: VFS is temporary home for file descriptor management for now. This
 * should go to individual process once we have those implemented.
 */

static _Atomic int s_next_fd_num = 0;

[[nodiscard]] int vfs_register_file(struct file *out, struct file_ops const *ops, struct vfs_fscontext *fs_context, void *data) {
    out->id = s_next_fd_num++;
    if (out->id == INT_MAX) {
        /*
         * it's more likely that UBSan catched signed integer overflow, but we
         * check for it anyway.
         */
        panic("vfs: TODO: Handle s_nextfdnum integer overflow");
    }
    out->ops = ops;
    out->data = data;
    out->fs_context = fs_context;
    fs_context->open_file_count++;
    return 0;
}

void vfs_unregister_file(struct file *self) {
    if (self == nullptr) {
        return;
    }
    self->fs_context->open_file_count--;
}

/******************************************************************************/

static struct list s_fstypes; /* struct vfs_fstype items */
static struct list s_mounts;  /* struct vfs_fscontext items */

/* Resolves and removes . and .. in the path. */
[[nodiscard]] static int remove_rel_path(char **newpath_out, char const *path) {
    int ret = 0;
    char *new_path = nullptr;
    size_t size = kstrlen(path) + 2; /* Leave room for / and nullptr terminator. */
    if (size == 0) {
        ret = -ENOMEM;
        goto fail;
    }
    new_path = heap_alloc(size, 0);
    if (new_path == nullptr) {
        ret = -ENOMEM;
        goto fail;
    }
    struct path_reader reader;
    pathreader_init(&reader, path);
    char *dest = new_path;
    while (1) {
        char const *name;
        ret = pathreader_next(&name, &reader);
        if (ret == -ENOENT) {
            ret = 0;
            break;
        }
        if (ret < 0) {
            goto out;
        }
        if (kstrcmp(name, ".") == 0) {
            /* Do nothing */
        } else if (kstrcmp(name, "..") == 0) {
            char *found_pos = kstrrchr(new_path, '/');
            if (found_pos == nullptr) {
                dest = new_path;
            } else {
                dest = found_pos;
            }
            *dest = '\0';
        } else if (name[0] != '\0') {
            *dest = '/';
            dest++;
            size_t name_len = kstrlen(name);
            vmemcpy(dest, name, name_len);
            dest += name_len;
        }
    }
    *dest = '\0';
    *newpath_out = new_path;
    goto out;
fail:
    heap_free(new_path);
out:
    return ret;
}

[[nodiscard]] static int mount(struct vfs_fstype *fstype, struct ldisk *disk, char const *mount_path) {
    struct vfs_fscontext *context;
    char *new_mount_path;
    int ret;
    ret = remove_rel_path(&new_mount_path, mount_path);

    if (ret < 0) {
        goto fail;
    }
    ret = fstype->ops->mount(&context, disk);
    if (ret < 0) {
        goto fail;
    }
    /*
     * Since unmounting can also technically fail, we don't want any errors
     * after this point.
     */
    list_insert_back(&s_mounts, &context->node, context);
    context->mount_path = new_mount_path;
    context->fstype = fstype;
    goto out;
fail:
    heap_free(new_mount_path);
out:
    return ret;
}

/* Returns ERR_INVAL if `mount_path` is not a mount point. */
[[nodiscard]] static int findmount(struct vfs_fscontext **out, char const *mount_path) {
    int ret = 0;
    char *new_mount_path = nullptr;
    ret = remove_rel_path(&new_mount_path, mount_path);
    if (ret < 0) {
        goto out;
    }
    assert(s_mounts.front != nullptr);
    struct vfs_fscontext *fs_context = nullptr;
    LIST_FOREACH(&s_mounts, mountnode) {
        struct vfs_fscontext *entry = mountnode->data;
        assert(entry);
        if (kstrcmp(entry->mount_path, new_mount_path) == 0) {
            fs_context = entry;
            break;
        }
    }
    if (fs_context == nullptr) {
        ret = -EINVAL;
        goto out;
    }
    *out = fs_context;
out:
    heap_free(new_mount_path);
    return ret;
}

[[nodiscard]] int vfs_mount(char const *fstype, struct ldisk *disk, char const *mount_path) {
    int ret = -ENODEV;
    if (fstype == nullptr) {
        /* Try all possible filesystems */
        LIST_FOREACH(&s_fstypes, fstypenode) {
            ret = mount(fstypenode->data, disk, mount_path);
            if ((ret < 0) && (ret != -EINVAL)) {
                /* If it was EINVAL, that's probably wrong filesystem type. For  others, abort and report the error. */
                goto out;
            } else if (ret == 0) {
                break;
            } else {
                ret = 0;
            }
        }
    } else {
        /* Find filesystem with given name. */
        struct vfs_fstype *fstyperesult = nullptr;
        LIST_FOREACH(&s_fstypes, fstypenode) {
            struct vfs_fstype *currentfstype = fstypenode->data;
            if (kstrcmp(currentfstype->name, fstype) == 0) {
                fstyperesult = currentfstype;
            }
        }
        if (fstyperesult == nullptr) {
            ret = -ENODEV;
            goto out;
        }
        ret = mount(fstyperesult, disk, mount_path);
        if (ret < 0) {
            goto out;
        }
    }
out:
    return ret;
}

[[nodiscard]] int vfs_umount(char const *mount_path) {
    int ret = 0;
    struct vfs_fscontext *fs_context;
    ret = findmount(&fs_context, mount_path);
    if (ret < 0) {
        goto out;
    }
    char *context_mount_path = fs_context->mount_path;
    ret = fs_context->fstype->ops->umount(fs_context);
    if (ret < 0) {
        goto out;
    }
    heap_free(context_mount_path);
out:
    return ret;
}

void vfs_register_fstype(struct vfs_fstype *out, char const *name, struct vfs_fstype_ops const *ops) {
    vmemset(out, 0, sizeof(*out));
    out->name = name;
    out->ops = ops;
    list_insert_back(&s_fstypes, &out->node, out);
}

void vfs_mount_root(void) {
    co_printf("vfs: mounting the first usable filesystem...\n");
    struct list *devlist = iodev_get_list(IODEV_TYPE_LOGICAL_DISK);
    if (devlist == nullptr || devlist->front == nullptr) {
        co_printf("no logical disks. Mounting dummyfs as root\n");
        int ret = vfs_mount("dummyfs", nullptr, "/");
        MUST_SUCCEED(ret);
        return;
    }
    LIST_FOREACH(devlist, devnode) {
        struct iodev *iodev = devnode->data;
        struct ldisk *disk = iodev->data;
        int status = vfs_mount(nullptr, disk, "/");
        if (status < 0) {
            continue;
        }
        break;
    }
}

[[nodiscard]] static int resolve_path(
    char const *path,
    void (*callback)(struct vfs_fscontext *fs_context, char const *path, void *data),
    void *data) {
    int ret = 0;
    char *newpath = nullptr;

    ret = remove_rel_path(&newpath, path);
    if (ret < 0) {
        goto fail;
    }
    /* There should be a rootfs at very least. */
    assert(s_mounts.front != nullptr);
    struct vfs_fscontext *result = nullptr;
    size_t lastmatchlen = 0;
    LIST_FOREACH(&s_mounts, mountnode) {
        struct vfs_fscontext *entry = mountnode->data;
        size_t len = kstrlen(entry->mount_path);
        if (lastmatchlen <= len) {
            if (kstrncmp(entry->mount_path, path, len) == 0) {
                result = entry;
                lastmatchlen = len;
            }
        }
    }
    assert(result != nullptr);
    callback(result, &newpath[lastmatchlen], data);
    goto out;
fail:
    heap_free(newpath);
out:
    return ret;
}

struct openfilecontext {
    struct file *fdresult;
    int flags;
    int ret;
};

static void resolve_path_callback_open_file(struct vfs_fscontext *fs_context, char const *path, void *data) {
    struct openfilecontext *context = data;
    if (fs_context->fstype->ops->open == nullptr) {
        context->ret = -ENOENT;
    } else {
        context->ret = fs_context->fstype->ops->open(&context->fdresult, fs_context, path, context->flags);
    }
}

[[nodiscard]] int vfs_open_file(struct file **out, char const *path, int flags) {
    struct openfilecontext context;
    context.flags = flags;
    int ret = resolve_path(path, resolve_path_callback_open_file, &context);
    if (ret < 0) {
        return ret;
    }
    if (context.ret < 0) {
        return context.ret;
    }
    *out = context.fdresult;
    return 0;
}

void vfs_close_file(struct file *fd) {
    fd->ops->close(fd);
}

struct open_dir_context {
    DIR *dirresult;
    int ret;
};

static void resolve_path_callback_open_directory(struct vfs_fscontext *fs_context, char const *path, void *data) {
    struct open_dir_context *context = data;
    if (fs_context->fstype->ops->open_directory == nullptr) {
        context->ret = -ENOENT;
    } else {
        context->ret = fs_context->fstype->ops->open_directory(&context->dirresult, fs_context, path);
    }
}

int vfs_open_directory(DIR **out, char const *path) {
    struct open_dir_context context;
    int ret = resolve_path(path, resolve_path_callback_open_directory, &context);
    if (ret < 0) {
        return ret;
    }
    if (context.ret < 0) {
        return context.ret;
    }
    *out = context.dirresult;
    return 0;
}

[[nodiscard]] int vfs_close_directory(DIR *dir) {
    if (dir == nullptr) {
        return -EBADF;
    }
    if (dir->fs_context->fstype->ops->close_directory == nullptr) {
        return -EBADF;
    }
    return dir->fs_context->fstype->ops->close_directory(dir);
}

[[nodiscard]] int vfs_read_directory(struct dirent *out, DIR *dir) {
    if (dir == nullptr) {
        return -EBADF;
    }
    if (dir->fs_context->fstype->ops->read_directory == nullptr) {
        return -EBADF;
    }
    return dir->fs_context->fstype->ops->read_directory(out, dir);
}

[[nodiscard]] ssize_t vfs_read_file(struct file *fd, void *buf, size_t len) {
    return fd->ops->read(fd, buf, len);
}

[[nodiscard]] ssize_t vfs_write_file(struct file *fd, void const *buf, size_t len) {
    return fd->ops->write(fd, buf, len);
}

[[nodiscard]] int vfs_seek_file(struct file *fd, off_t offset, int whence) {
    return fd->ops->seek(fd, offset, whence);
}
