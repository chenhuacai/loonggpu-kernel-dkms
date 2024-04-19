#
# Copyright 2017 Advanced Micro Devices, Inc.
#
# Permission is hereby granted, free of charge, to any person obtaining a
# copy of this software and associated documentation files (the "Software"),
# to deal in the Software without restriction, including without limitation
# the rights to use, copy, modify, merge, publish, distribute, sublicense,
# and/or sell copies of the Software, and to permit persons to whom the
# Software is furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
# THE COPYRIGHT HOLDER(S) OR AUTHOR(S) BE LIABLE FOR ANY CLAIM, DAMAGES OR
# OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
# ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
# OTHER DEALINGS IN THE SOFTWARE.
#

LOONGKCD_FILES	:= $(LOONGKCD_PATH)/kfd_module.o \
		$(LOONGKCD_PATH)/kfd_device.o \
		$(LOONGKCD_PATH)/kfd_chardev.o \
		$(LOONGKCD_PATH)/kfd_topology.o \
		$(LOONGKCD_PATH)/kfd_pasid.o \
		$(LOONGKCD_PATH)/kfd_flat_memory.o \
		$(LOONGKCD_PATH)/kfd_process.o \
		$(LOONGKCD_PATH)/kfd_queue.o \
		$(LOONGKCD_PATH)/kfd_mqd_manager.o \
		$(LOONGKCD_PATH)/kfd_mqd_manager_lg200.o \
		$(LOONGKCD_PATH)/kfd_kernel_queue.o \
		$(LOONGKCD_PATH)/kfd_packet_manager.o \
		$(LOONGKCD_PATH)/kfd_packet_manager_lg200.o \
		$(LOONGKCD_PATH)/kfd_process_queue_manager.o \
		$(LOONGKCD_PATH)/kfd_device_queue_manager.o \
		$(LOONGKCD_PATH)/kfd_device_queue_manager_lg200.o \
		$(LOONGKCD_PATH)/kfd_interrupt.o \
		$(LOONGKCD_PATH)/kfd_events.o \
		$(LOONGKCD_PATH)/lg200_event_interrupt.o \
		$(LOONGKCD_PATH)/kfd_smi_events.o \
		$(LOONGKCD_PATH)/kfd_crat.o \
		$(LOONGKCD_PATH)/kfd_debug.o

ifneq ($(CONFIG_DEBUG_FS),)
LOONGKCD_FILES += $(LOONGKCD_PATH)/kfd_debugfs.o
endif

ifneq ($(CONFIG_HSA_AMD_SVM),)
LOONGKCD_FILES += $(LOONGKCD_PATH)/kfd_svm.o \
		$(LOONGKCD_PATH)/kfd_migrate.o
endif
