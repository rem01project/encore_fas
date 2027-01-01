// SPDX-License-Identifier: GPL-2.0-only

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/sched/cputime.h>

#include "fas_lkm_backend.h"

#ifdef FAS_KALLRECON

#include "kallrecon/lib/core.h"
#include "kallrecon/lib/hint.h"

#ifndef __nocfi
    #define __nocfi
#endif

#ifdef FAS_UPROBE_OBJ
static typeof(uprobe_register) *fas_uprobe_register_fn;
static typeof(uprobe_unregister_nosync) *fas_uprobe_unregister_nosync_fn;
static typeof(uprobe_unregister_sync) *fas_uprobe_unregister_sync_fn;
#else
static typeof(uprobe_register) *fas_uprobe_register_fn;
static typeof(uprobe_unregister) *fas_uprobe_unregister_fn;
#endif

#ifdef FAS_UPROBE_OBJ
__nocfi
struct uprobe *fas_call_uprobe_register(struct inode *inode, loff_t offset,
                                         loff_t ref_ctr_offset,
                                         struct uprobe_consumer *uc) {
    return fas_uprobe_register_fn(inode, offset, ref_ctr_offset, uc);
}

__nocfi
void fas_call_uprobe_unregister_nosync(struct uprobe *up, struct uprobe_consumer *uc) {
    fas_uprobe_unregister_nosync_fn(up, uc);
}

__nocfi
void fas_call_uprobe_unregister_sync(void) {
    fas_uprobe_unregister_sync_fn();
}
#else
__nocfi
int fas_call_uprobe_register(struct inode *inode, loff_t offset, struct uprobe_consumer *uc) {
    return fas_uprobe_register_fn(inode, offset, uc);
}

__nocfi
void fas_call_uprobe_unregister(struct inode *inode, loff_t offset, struct uprobe_consumer *uc) {
    fas_uprobe_unregister_fn(inode, offset, uc);
}
#endif

static u64 (*fas_task_sched_runtime_fn)(struct task_struct *);

__nocfi
bool fas_call_task_sched_runtime(struct task_struct *p, u64 *ns) {
    if (!fas_task_sched_runtime_fn)
        return false;
    *ns = fas_task_sched_runtime_fn(p);
    return true;
}

#define FAS_KALLSYMS_SCAN_BACK (16UL << 20)

__nocfi
static int fas_resolve(const char *name, unsigned long *out) {
    unsigned long addr = kallsyms_name_to_addr(name);

    if (!addr && kallrecon_klp)
        addr = kallrecon_klp(name);
    if (!addr) {
        pr_err("encore_fas: symbol '%s' not found\n", name);
        return -ENOENT;
    }
    *out = addr;
    return 0;
}

__nocfi
int fas_kallsyms_init(void) {
    const struct kallrecon_hint hint = {.scan_back = FAS_KALLSYMS_SCAN_BACK};
    unsigned long addr;
    int ret;

    ret = kallrecon_supply(&hint);
    if (ret)
        return ret;

    find_kallsyms_base();
    if (!klnum_val) {
        pr_err("encore_fas: kallsyms discovery failed (reason %d)\n",
               kallrecon_fail_reason());
        return -ENODATA;
    }

    ret = fas_resolve("uprobe_register", &addr);
    if (ret)
        return ret;
    fas_uprobe_register_fn = (typeof(fas_uprobe_register_fn))addr;

#ifdef FAS_UPROBE_OBJ
    ret = fas_resolve("uprobe_unregister_nosync", &addr);
    if (ret)
        return ret;
    fas_uprobe_unregister_nosync_fn = (typeof(fas_uprobe_unregister_nosync_fn))addr;

    ret = fas_resolve("uprobe_unregister_sync", &addr);
    if (ret)
        return ret;
    fas_uprobe_unregister_sync_fn = (typeof(fas_uprobe_unregister_sync_fn))addr;
#else
    ret = fas_resolve("uprobe_unregister", &addr);
    if (ret)
        return ret;
    fas_uprobe_unregister_fn = (typeof(fas_uprobe_unregister_fn))addr;
#endif

    addr = kallsyms_name_to_addr("task_sched_runtime");
    if (!addr && kallrecon_klp)
        addr = kallrecon_klp("task_sched_runtime");
    if (addr)
        fas_task_sched_runtime_fn = (typeof(fas_task_sched_runtime_fn))addr;
    else
        pr_warn("encore_fas: task_sched_runtime not found, exec_ns will lag by up to one tick\n");

    pr_info("encore_fas: resolved uprobe_register/unregister via kallrecon (%u symbols indexed)\n",
            klnum_val);
    return 0;
}

#else

bool fas_call_task_sched_runtime(struct task_struct *p, u64 *ns) {
    *ns = task_sched_runtime(p);
    return true;
}

#ifdef FAS_UPROBE_OBJ
struct uprobe *fas_call_uprobe_register(struct inode *inode, loff_t offset,
                                         loff_t ref_ctr_offset,
                                         struct uprobe_consumer *uc) {
    return uprobe_register(inode, offset, ref_ctr_offset, uc);
}

void fas_call_uprobe_unregister_nosync(struct uprobe *up, struct uprobe_consumer *uc) {
    uprobe_unregister_nosync(up, uc);
}

void fas_call_uprobe_unregister_sync(void) {
    uprobe_unregister_sync();
}
#else
int fas_call_uprobe_register(struct inode *inode, loff_t offset,
                             struct uprobe_consumer *uc) {
    return uprobe_register(inode, offset, uc);
}

void fas_call_uprobe_unregister(struct inode *inode, loff_t offset,
                                struct uprobe_consumer *uc) {
    uprobe_unregister(inode, offset, uc);
}
#endif

int fas_kallsyms_init(void) {
    pr_info("encore_fas: built-in, using direct uprobe API\n");
    return 0;
}

#endif /* FAS_KALLRECON */
