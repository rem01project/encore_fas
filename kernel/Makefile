# SPDX-License-Identifier: GPL-2.0-only

obj-$(CONFIG_ENCORE_FAS) += encore_fas.o
encore_fas-y := encore_fas_main.o encore_fas_device.o encore_fas_session.o encore_fas_uprobe.o \
                encore_fas_kallsyms.o

ifeq ($(KERNELRELEASE),)

KDIR ?= /lib/modules/$(shell uname -r)/build
HOSTCC ?= cc

all: tools/check_symbol
	$(MAKE) -C $(KDIR) M=$(CURDIR) CONFIG_ENCORE_FAS=m modules
	@if [ -f $(KDIR)/vmlinux ]; then \
		tools/check_symbol encore_fas.ko $(KDIR)/vmlinux; \
	else \
		echo "-- no vmlinux in KDIR, skipping symbol check"; \
	fi

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f tools/check_symbol

tools/check_symbol: tools/check_symbol.c
	$(HOSTCC) $< -o $@

.PHONY: all clean

else

fas_srcdir := $(patsubst %/,%,$(dir $(realpath $(lastword $(MAKEFILE_LIST)))))
fas_git := git -C $(fas_srcdir)
fas_git_version := $(shell $(fas_git) rev-list --count HEAD 2>/dev/null)
fas_git_branch := $(shell $(fas_git) rev-parse --abbrev-ref HEAD 2>/dev/null)

ifneq ($(fas_git_version),)
ccflags-y += -DFAS_VERSION=$(fas_git_version)
ccflags-y += -DFAS_BRANCH=\"$(fas_git_branch)\"
endif

ccflags-y += -I$(fas_srcdir)/internal -I$(fas_srcdir)/../uapi

# KallRecon: resolves uprobe_register()/uprobe_unregister() (not exported to
# modules) via a reconstructed kallsyms table. See encore_fas_kallsyms.c.
include $(fas_srcdir)/kallrecon/deps.mk
encore_fas-y += $(addprefix kallrecon/,$(DEPS_LIB_OBJS))
ccflags-y += -I$(fas_srcdir)/kallrecon/$(DEPS_LIB_INCS)
ccflags-y += -std=gnu11 -Wno-declaration-after-statement -Wno-unused-variable \
             -Wno-unused-function -Wno-strict-prototypes

endif
