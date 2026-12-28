# Makefile of modem_v1

ccflags-y += -I$(src) \
		-DCONFIG_CP_PMUCAL \
		-DCONFIG_OPTION_REGION=\"$(CONFIG_OPTION_REGION)\"

sec_modem_v1-y := modem_main.o modem_variation.o modem_io_device.o modem_utils.o modem_dump.o

sec_modem_v1-$(CONFIG_LINK_DEVICE_MEMORY) += link_device_memory_main.o \
				    link_device_memory_snapshot.o \
				    link_device_memory_command.o \
				    link_device_memory_flow_control.o \
				    link_device_memory_debug.o

sec_modem_v1-$(CONFIG_LINK_DEVICE_SHMEM) += link_device_shmem.o \
				   link_device_memory_snapshot.o \
				   link_device_memory_flow_control.o \
				   link_device_memory_debug.o \
				   link_device_memory_sbd.o

sec_modem_v1-$(CONFIG_UMTS_MODEM_SS310AP) += modem_ctrl_ss310ap.o modem_pmu_cp.o

sec_modem_v1-$(CONFIG_LINK_CONTROL_MSG_IOSM) += link_ctrlmsg_iosm.o
sec_modem_v1-$(CONFIG_LINK_CONTROL_MSG_COMMAND) += link_ctrlmsg_command.o

sec_modem_v1-$(CONFIG_DEBUG_PKTLOG) += modem_pktlog.o

sec_modem_v1-$(CONFIG_CP_ZEROCOPY) += link_rx_zerocopy.o

ifeq ($(CONFIG_RPS), y)
ifeq ($(CONFIG_ARGOS), y)
sec_modem_v1-y += modem_argos_notifier.o
endif
endif

sec_modem_v1-$(CONFIG_UART_SWITCH) += uart_switch.o

obj-$(CONFIG_SEC_SIPC_MODEM_IF) += sec_modem_v1.o

