fimc-is-objs	:= fimc-is-core.o \
		fimc-is-spi.o \
		fimc-is-debug.o \
		fimc-is-mem.o \
		fimc-is-pipe.o \
		fimc-is-framemgr.o \
		fimc-is-groupmgr.o \
		fimc-is-resourcemgr.o \
		fimc-is-devicemgr.o \
		fimc-is-video.o \
		fimc-is-video-sensor.o \
		fimc-is-video-3aa.o \
		fimc-is-video-3aac.o \
		fimc-is-video-3aap.o \
		fimc-is-video-3aaf.o \
		fimc-is-video-3aag.o \
		fimc-is-video-isp.o \
		fimc-is-video-ispc.o \
		fimc-is-video-ispp.o \
		fimc-is-video-mec.o \
		fimc-is-video-dis.o \
		fimc-is-video-disc.o \
		fimc-is-video-mcs.o \
		fimc-is-video-mcsp.o \
		fimc-is-video-vra.o \
		fimc-is-video-ssvc0.o \
		fimc-is-video-ssvc1.o \
		fimc-is-video-ssvc2.o \
		fimc-is-video-ssvc3.o \
		fimc-is-video-pafrdma.o \
		fimc-is-subdev-ctrl.o \
		fimc-is-device-ischain.o \
		fimc-is-time.o \
		fimc-is-dvfs.o \
		fimc-is-dt.o \
		fimc-is-clk-gate.o \
		fimc-is-binary.o \
		fimc-is-i2c-config.o

obj-$(CONFIG_DCP_V1_0) += fimc-is-video-dcp.o \
			       fimc-is-video-dcps.o \
			       fimc-is-video-dcpc.o

ifeq ($(CONFIG_USE_DIRECT_IS_CONTROL),y)
fimc-is-objs += fimc-is-interface-wrap.o
else
fimc-is-objs += fimc-is-interface-wrap-fw.o
fimc-is-objs += fimc-is-interface.o
endif

ifeq ($(CONFIG_USE_SENSOR_GROUP),y)
fimc-is-objs += fimc-is-device-sensor_v2.o
else
fimc-is-objs += fimc-is-device-sensor.o
endif

ifeq ($(CONFIG_VIDEO_EXYNOS_FIMC_IS2),m)
fimc-is-objs += fimc-is-device-csi_v4.o \
	hardware/api/fimc-is-hw-api-common.o \
	hardware/api/fimc-is-hw-api-mcscaler-v410.o \
	hardware/api/fimc-is-hw-api-vra.o \
	hardware/fimc-is-hw-3aa.o \
	hardware/fimc-is-hw-control.o \
	hardware/fimc-is-hw-djag.o \
	hardware/fimc-is-hw-dm.o \
	hardware/fimc-is-hw-isp.o \
	hardware/fimc-is-hw-mcscaler-v2.o \
	hardware/fimc-is-hw-paf-rdma.o \
	hardware/fimc-is-hw-tdnr-v2.o \
	hardware/fimc-is-hw-tpu.o \
	hardware/fimc-is-hw-uvsp-cac.o \
	hardware/fimc-is-hw-vra.o \
	interface/fimc-is-interface-ddk.o \
	interface/fimc-is-interface-ischain.o \
	interface/fimc-is-interface-library.o \
	interface/fimc-is-interface-vra.o \
	$(if $(CONFIG_SHADOW_CALL_STACK),interface/fimc-is-scs-trampoline.o) \
	ischain/fimc-is-v6_10_0/fimc-is-hw-chain.o \
	ischain/fimc-is-v6_10_0/fimc-is-hw-dvfs.o \
	ischain/fimc-is-v6_10_0/fimc-is-hw-pwr.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-3aa.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-3ac.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-3ap.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-isp.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-ixc.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-ixp.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-mcs.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-mcsp.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-mexc.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-paf.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-sensor.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-sensor_vc0.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-sensor_vc1.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-sensor_vc2.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-sensor_vc3.o \
	ischain/fimc-is-v6_10_0/fimc-is-subdev-vra.o \
	ischain/fimc-is-v6_10_0/setup-fimc-is.o \
	ischain/fimc-is-v6_10_0/setup-fimc-is-sensor.o \
	ischain/setup-fimc-is-module.o \
	sensor/csi2/fimc-is-hw-csi-v5_1.o \
	sensor/fimc-is-helper-i2c.o \
	sensor/module_framework/actuator/fimc-is-actuator-dw9817.o \
	sensor/module_framework/actuator/fimc-is-helper-actuator-i2c.o \
	sensor/module_framework/cis/fimc-is-cis-4ha.o \
	sensor/module_framework/cis/fimc-is-cis-gc5035.o \
	sensor/module_framework/cis/fimc-is-cis-gw1.o \
	sensor/module_framework/cis/fimc-is-cis-imx616.o \
	sensor/module_framework/cis/fimc-is-cis.o \
	sensor/module_framework/companion/fimc-is-companion.o \
	sensor/module_framework/fimc-is-control-actuator.o \
	sensor/module_framework/fimc-is-control-sensor.o \
	sensor/module_framework/fimc-is-device-sensor-peri.o \
	sensor/module_framework/fimc-is-interface-actuator.o \
	sensor/module_framework/fimc-is-interface-sensor.o \
	sensor/module_framework/flash/fimc-is-flash-sm5713.o \
	sensor/module_framework/modules/fimc-is-device-module-4ha.o \
	sensor/module_framework/modules/fimc-is-device-module-base.o \
	sensor/module_framework/modules/fimc-is-device-module-gc5035.o \
	sensor/module_framework/modules/fimc-is-device-module-gw1.o \
	sensor/module_framework/modules/fimc-is-device-module-imx616.o \
	sensor/module_framework/pafstat/fimc-is-hw-pafstat-v1_0.o \
	sensor/module_framework/pafstat/fimc-is-pafstat.o \
	vendor/mcd_v2/crc32.o \
	vendor/mcd_v2/fimc-is-device-eeprom.o \
	vendor/mcd_v2/fimc-is-sec-define.o \
	vendor/mcd_v2/fimc-is-sec-util.o \
	vendor/mcd_v2/fimc-is-sysfs.o \
	vendor/mcd_v2/fimc-is-vender.o
obj-$(CONFIG_VIDEO_EXYNOS_FIMC_IS2) += fimc-is.o
else
obj-$(CONFIG_EXYNOS_DEVICE_MIPI_CSIS) += fimc-is-device-csi.o
obj-$(CONFIG_EXYNOS_DEVICE_MIPI_CSIS_VER2) += fimc-is-device-csi_v2.o
obj-$(CONFIG_EXYNOS_DEVICE_MIPI_CSIS_VER3) += fimc-is-device-csi_v3.o
obj-$(CONFIG_EXYNOS_DEVICE_MIPI_CSIS_VER4) += fimc-is-device-csi_v4.o

obj-$(CONFIG_EXYNOS_FIMC_BNS) += fimc-is-device-flite.o

obj-$(CONFIG_VIDEO_EXYNOS_FIMC_IS2) += fimc-is.o
obj-$(CONFIG_VIDEO_EXYNOS_FIMC_IS2) += sensor/
obj-$(CONFIG_VIDEO_EXYNOS_FIMC_IS2) += ischain/
obj-$(CONFIG_VIDEO_EXYNOS_FIMC_IS2) += vendor/
obj-$(CONFIG_VIDEO_EXYNOS_FIMC_IS2) += hardware/
obj-$(CONFIG_VIDEO_EXYNOS_FIMC_IS2) += interface/
obj-$(CONFIG_USE_DIRECT_IS_CONTROL) += hardware/
obj-$(CONFIG_USE_DIRECT_IS_CONTROL) += interface/
endif

subdir-ccflags-y := -I$(srctree)/drivers/media/platform/exynos/fimc-is2
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/include
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/interface
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/hardware
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/hardware/api
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/vendor
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/sensor/csi
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/sensor/module_framework
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/vendor/mcd/preprocessor
subdir-ccflags-$(CONFIG_FIMC_IS_V3_1_1) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v3_1_1
subdir-ccflags-$(CONFIG_FIMC_IS_V3_11_0) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v3_11_0
subdir-ccflags-$(CONFIG_FIMC_IS_V3_20_0) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v3_20_0
subdir-ccflags-$(CONFIG_FIMC_IS_V4_0_0) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v4_0_0
subdir-ccflags-$(CONFIG_FIMC_IS_V4_3_0) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v4_3_0
subdir-ccflags-$(CONFIG_FIMC_IS_V5_10_0) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v5_10_0
subdir-ccflags-$(CONFIG_FIMC_IS_V5_15_0) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v5_15_0
subdir-ccflags-$(CONFIG_FIMC_IS_V5_2_0) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v5_2_0
subdir-ccflags-$(CONFIG_FIMC_IS_V6_0_0) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v6_0_0
subdir-ccflags-$(CONFIG_FIMC_IS_V6_10_0) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v6_10_0
subdir-ccflags-$(CONFIG_FIMC_IS_V7_0_0) += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/ischain/fimc-is-v7_0_0

ifeq ($(CONFIG_VENDER_MCD),y)
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/vendor/mcd
else ifeq ($(CONFIG_VENDER_MCD_V2),y)
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/vendor/mcd_v2
else
subdir-ccflags-y += -I$(srctree)/drivers/media/platform/exynos/fimc-is2/vendor/default
endif