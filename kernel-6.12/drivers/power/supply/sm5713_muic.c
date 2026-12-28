// SPDX-License-Identifier: GPL-2.0-only

#include <linux/bitops.h>
#include <linux/debugfs.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/power_supply.h>
#include <linux/regmap.h>
#include <linux/sec_class.h>
#include <linux/workqueue.h>

#define SM5713_MUIC_DEVICEID		0x00
#define SM5713_MUIC_INT2		0x02
#define SM5713_MUIC_INTMASK2		0x04
#define SM5713_MUIC_CNTL		0x05
#define SM5713_MUIC_MANUAL_SW		0x06
#define SM5713_MUIC_DEVICETYPE1		0x07
#define SM5713_MUIC_DEVICETYPE2		0x08
#define SM5713_MUIC_AFCCNTL		0x09
#define SM5713_MUIC_AFCTXD		0x0a
#define SM5713_MUIC_VBUS_VOLTAGE1	0x0c
#define SM5713_MUIC_VBUS_VOLTAGE2	0x0d
#define SM5713_MUIC_AFC_CNTL2		0x31
#define SM5713_MUIC_ADC			0x51
#define SM5713_MUIC_CFG1		0x68

#define SM5713_MUIC_INT2_AFC_TA_ATTACHED	BIT(0)
#define SM5713_MUIC_INT2_AFC_ACCEPTED		BIT(1)
#define SM5713_MUIC_INT2_AFC_ERROR		BIT(5)
#define SM5713_MUIC_AFCCTRL_ENAFC		BIT(0)
#define SM5713_MUIC_AFCCTRL_DP_RESET		BIT(1)
#define SM5713_MUIC_AFCCTRL_DIS_AFC		BIT(5)
#define SM5713_MUIC_AFCCTRL_QC20_9V		BIT(6)
#define SM5713_MUIC_HV_9V			0x46

#define SM5713_MUIC_DT1_SDP		BIT(1)
#define SM5713_MUIC_DT1_DCP		BIT(2)
#define SM5713_MUIC_DT1_CDP		BIT(3)
#define SM5713_MUIC_DT1_AFC		BIT(5)
#define SM5713_MUIC_DT1_QC20		BIT(6)

#define SM5713_MUIC_DT2_OTG		BIT(4)

#define SM5713_MUIC_CNTL_MANUAL		BIT(2)
#define SM5713_MUIC_CFG1_MAN_SW		BIT(2)
#define SM5713_MUIC_CNTL_USB_PATH	BIT(4)
#define SM5713_MUIC_SW_OPEN		0x0
#define SM5713_MUIC_SW_USB		0x9

#define SM5713_MUIC_POLL_PERIOD		msecs_to_jiffies(2000)

struct sm5713_muic {
	struct device *dev;
	struct regmap *regmap;
	struct power_supply *psy;
	struct mutex lock;
	struct delayed_work work;
	struct delayed_work afc_work;
	struct device *switch_dev;
	bool suspended;
	bool online;
	bool otg;
	bool hv_9v;
	bool afc_tried;
	bool afc_disable;
	int usb_type;
	u32 devtype1;
	u32 devtype2;
	u32 adc;
	u32 cntl;
};

static int sm5713_muic_decode(u32 dt1)
{
	if (dt1 & (SM5713_MUIC_DT1_AFC | SM5713_MUIC_DT1_QC20))
		return POWER_SUPPLY_USB_TYPE_DCP;
	if (dt1 & SM5713_MUIC_DT1_DCP)
		return POWER_SUPPLY_USB_TYPE_DCP;
	if (dt1 & SM5713_MUIC_DT1_CDP)
		return POWER_SUPPLY_USB_TYPE_CDP;
	if (dt1 & SM5713_MUIC_DT1_SDP)
		return POWER_SUPPLY_USB_TYPE_SDP;

	return POWER_SUPPLY_USB_TYPE_UNKNOWN;
}

static void sm5713_muic_afc_work(struct work_struct *work)
{
	struct sm5713_muic *muic =
		container_of(to_delayed_work(work), struct sm5713_muic, afc_work);
	u32 dt1 = 0, intmask2 = 0, irqafc = 0;
	bool dpreset = false;
	bool ok = false;
	int retry;

	mutex_lock(&muic->lock);
	if (muic->suspended || regmap_read(muic->regmap, SM5713_MUIC_DEVICETYPE1, &dt1))
		goto out;

	if (muic->afc_disable) {
		regmap_update_bits(muic->regmap, SM5713_MUIC_AFCCNTL,
				   GENMASK(7, 6) | SM5713_MUIC_AFCCTRL_ENAFC |
				   SM5713_MUIC_AFCCTRL_DIS_AFC,
				   SM5713_MUIC_AFCCTRL_DIS_AFC);
		if (muic->hv_9v) {
			muic->hv_9v = false;
			if (muic->psy)
				power_supply_changed(muic->psy);
		}
		goto out;
	}

	if (dt1 & SM5713_MUIC_DT1_QC20) {
		regmap_update_bits(muic->regmap, SM5713_MUIC_AFCCNTL,
				   GENMASK(7, 6) | SM5713_MUIC_AFCCTRL_DIS_AFC,
				   SM5713_MUIC_AFCCTRL_QC20_9V);
		ok = true;
		dev_info(muic->dev, "QC2.0 9V enabled\n");
	} else if (dt1 & (SM5713_MUIC_DT1_AFC | SM5713_MUIC_DT1_DCP)) {
		u32 afccntl = 0, afccntl2 = 0;

		regmap_update_bits(muic->regmap, SM5713_MUIC_AFC_CNTL2,
				   BIT(7), BIT(7));
		regmap_update_bits(muic->regmap, SM5713_MUIC_AFCCNTL,
				   SM5713_MUIC_AFCCTRL_DIS_AFC, 0);
		regmap_read(muic->regmap, SM5713_MUIC_AFCCNTL, &afccntl);
		regmap_read(muic->regmap, SM5713_MUIC_AFC_CNTL2, &afccntl2);

		regmap_write(muic->regmap, SM5713_MUIC_AFCTXD, SM5713_MUIC_HV_9V);
		regmap_read(muic->regmap, SM5713_MUIC_INTMASK2, &intmask2);
		regmap_write(muic->regmap, SM5713_MUIC_INTMASK2, intmask2 | 0x3f);
		regmap_update_bits(muic->regmap, SM5713_MUIC_AFCCNTL,
				   SM5713_MUIC_AFCCTRL_ENAFC,
				   SM5713_MUIC_AFCCTRL_ENAFC);

		for (retry = 0; retry < 20; retry++) {
			msleep(50);
			if (regmap_read(muic->regmap, SM5713_MUIC_INT2, &irqafc))
				break;
			if (irqafc & SM5713_MUIC_INT2_AFC_ACCEPTED) {
				ok = true;
				break;
			}
			if ((irqafc & SM5713_MUIC_INT2_AFC_TA_ATTACHED) && dpreset) {
				ok = true;
				break;
			}
			if (irqafc & SM5713_MUIC_INT2_AFC_ERROR) {
				regmap_update_bits(muic->regmap, SM5713_MUIC_AFCCNTL,
						   SM5713_MUIC_AFCCTRL_ENAFC, 0);
				regmap_update_bits(muic->regmap, SM5713_MUIC_AFCCNTL,
						   SM5713_MUIC_AFCCTRL_DP_RESET,
						   SM5713_MUIC_AFCCTRL_DP_RESET);
				dpreset = true;
			}
		}

		regmap_update_bits(muic->regmap, SM5713_MUIC_AFCCNTL,
				   SM5713_MUIC_AFCCTRL_ENAFC, 0);
		regmap_write(muic->regmap, SM5713_MUIC_INTMASK2, intmask2 & 0xc0);
		dev_info(muic->dev,
			 "AFC 9V handshake %s (irqafc=%#04x dt1=%#04x afccntl=%#04x cntl2=%#04x)\n",
			 ok ? "accepted" : "failed", irqafc, dt1, afccntl, afccntl2);
	}

	if (ok != muic->hv_9v) {
		muic->hv_9v = ok;
		if (muic->psy)
			power_supply_changed(muic->psy);
	}
out:
	mutex_unlock(&muic->lock);
}

static ssize_t afc_disable_show(struct device *dev,
				struct device_attribute *attr, char *buf)
{
	struct sm5713_muic *muic = dev_get_drvdata(dev);
	bool disabled;

	mutex_lock(&muic->lock);
	disabled = muic->afc_disable;
	mutex_unlock(&muic->lock);

	return sysfs_emit(buf, "%d\n", disabled ? 1 : 0);
}

static ssize_t afc_disable_store(struct device *dev,
				 struct device_attribute *attr,
				 const char *buf, size_t count)
{
	struct sm5713_muic *muic = dev_get_drvdata(dev);
	bool disable;
	int ret;

	ret = kstrtobool(buf, &disable);
	if (ret)
		return ret;

	mutex_lock(&muic->lock);
	muic->afc_disable = disable;
	if (disable) {
		regmap_update_bits(muic->regmap, SM5713_MUIC_AFCCNTL,
				   GENMASK(7, 6) | SM5713_MUIC_AFCCTRL_ENAFC |
				   SM5713_MUIC_AFCCTRL_DIS_AFC,
				   SM5713_MUIC_AFCCTRL_DIS_AFC);
		if (muic->hv_9v) {
			regmap_update_bits(muic->regmap, SM5713_MUIC_AFCCNTL,
					   SM5713_MUIC_AFCCTRL_DP_RESET,
					   SM5713_MUIC_AFCCTRL_DP_RESET);
			muic->hv_9v = false;
			if (muic->psy)
				power_supply_changed(muic->psy);
		}
		cancel_delayed_work(&muic->afc_work);
	} else {
		regmap_update_bits(muic->regmap, SM5713_MUIC_AFCCNTL,
				   SM5713_MUIC_AFCCTRL_DIS_AFC, 0);
		if ((muic->devtype1 & (SM5713_MUIC_DT1_AFC | SM5713_MUIC_DT1_QC20)) ||
		    muic->usb_type == POWER_SUPPLY_USB_TYPE_DCP) {
			muic->afc_tried = true;
			schedule_delayed_work(&muic->afc_work,
					      msecs_to_jiffies(100));
		}
	}
	mutex_unlock(&muic->lock);

	return count;
}

static DEVICE_ATTR(afc_disable, 0664, afc_disable_show, afc_disable_store);

static void sm5713_muic_poll(struct work_struct *work)
{
	struct sm5713_muic *muic =
		container_of(to_delayed_work(work), struct sm5713_muic, work);
	u32 dt1, dt2;

	mutex_lock(&muic->lock);

	if (!regmap_read(muic->regmap, SM5713_MUIC_DEVICETYPE1, &dt1) &&
	    !regmap_read(muic->regmap, SM5713_MUIC_DEVICETYPE2, &dt2)) {
		bool otg = dt2 & SM5713_MUIC_DT2_OTG;
		int usb_type = sm5713_muic_decode(dt1);
		u32 adc, cntl;

		regmap_read(muic->regmap, SM5713_MUIC_ADC, &adc);
		regmap_read(muic->regmap, SM5713_MUIC_CNTL, &cntl);

		bool changed = (otg != muic->otg || usb_type != muic->usb_type);

		if (changed) {
			dev_info(muic->dev,
				 "type %d -> %d, otg %d -> %d (DEVICETYPE1 %#04x DEVICETYPE2 %#04x ADC %#04x CNTL %#04x)\n",
				 muic->usb_type, usb_type, muic->otg, otg,
				 dt1, dt2, adc, cntl);

			if (otg != muic->otg) {
				regmap_update_bits(muic->regmap,
						   SM5713_MUIC_MANUAL_SW,
						   GENMASK(5, 0),
						   otg ? SM5713_MUIC_SW_USB :
							 SM5713_MUIC_SW_OPEN);
				regmap_update_bits(muic->regmap,
						   SM5713_MUIC_CNTL,
						   SM5713_MUIC_CNTL_MANUAL | SM5713_MUIC_CNTL_USB_PATH,
						   SM5713_MUIC_CNTL_MANUAL | (otg ? SM5713_MUIC_CNTL_USB_PATH : 0));
				regmap_update_bits(muic->regmap,
						   SM5713_MUIC_CFG1,
						   SM5713_MUIC_CFG1_MAN_SW,
						   otg ? SM5713_MUIC_CFG1_MAN_SW : 0);
			}
		}

		bool data_online;

		muic->devtype1 = dt1;
		muic->devtype2 = dt2;
		muic->otg = otg;
		muic->usb_type = usb_type;
		data_online = (usb_type == POWER_SUPPLY_USB_TYPE_SDP ||
			       usb_type == POWER_SUPPLY_USB_TYPE_CDP);
		if (data_online != muic->online) {
			if (data_online)
				pm_stay_awake(muic->dev);
			else
				pm_relax(muic->dev);
		}
		muic->online = data_online;
		muic->adc = adc;
		muic->cntl = cntl;

		if ((dt1 & (SM5713_MUIC_DT1_AFC | SM5713_MUIC_DT1_QC20)) ||
		    usb_type == POWER_SUPPLY_USB_TYPE_DCP) {
			if (!muic->afc_disable && !muic->hv_9v && !muic->afc_tried) {
				muic->afc_tried = true;
				schedule_delayed_work(&muic->afc_work,
						      msecs_to_jiffies(100));
			}
		} else {
			muic->hv_9v = false;
			muic->afc_tried = false;
			cancel_delayed_work(&muic->afc_work);
		}

		if (changed && muic->psy)
			power_supply_changed(muic->psy);
	}

	mutex_unlock(&muic->lock);

	if (muic->suspended)
		return;

	schedule_delayed_work(&muic->work, SM5713_MUIC_POLL_PERIOD);
}

static int sm5713_muic_set_otg(struct sm5713_muic *muic, bool on)
{
	int ret;

	mutex_lock(&muic->lock);

	ret = regmap_update_bits(muic->regmap, SM5713_MUIC_MANUAL_SW,
				 GENMASK(5, 0),
				 on ? SM5713_MUIC_SW_USB : SM5713_MUIC_SW_OPEN);
	if (!ret)
		ret = regmap_update_bits(muic->regmap, SM5713_MUIC_CNTL,
					 SM5713_MUIC_CNTL_MANUAL | SM5713_MUIC_CNTL_USB_PATH,
					 SM5713_MUIC_CNTL_MANUAL | (on ? SM5713_MUIC_CNTL_USB_PATH : 0));
	if (!ret)
		ret = regmap_update_bits(muic->regmap, SM5713_MUIC_CFG1,
					 SM5713_MUIC_CFG1_MAN_SW,
					 on ? SM5713_MUIC_CFG1_MAN_SW : 0);

	mutex_unlock(&muic->lock);

	dev_info(muic->dev, "otg %s\n", on ? "on" : "off");

	return ret;
}

static struct sm5713_muic *sm5713_muic_inst;

void sm5713_muic_set_host_path(bool on)
{
	if (sm5713_muic_inst)
		sm5713_muic_set_otg(sm5713_muic_inst, on);
}
EXPORT_SYMBOL_GPL(sm5713_muic_set_host_path);

static ssize_t sm5713_muic_otg_write(struct file *file,
				     const char __user *ubuf,
				     size_t count, loff_t *ppos)
{
	struct seq_file *s = file->private_data;
	struct sm5713_muic *muic = s->private;
	unsigned int value;
	char buf[8];

	if (count == 0 || count >= sizeof(buf))
		return -EINVAL;
	if (copy_from_user(buf, ubuf, count))
		return -EFAULT;
	buf[count] = '\0';

	if (kstrtouint(buf, 0, &value))
		return -EINVAL;

	if (sm5713_muic_set_otg(muic, value))
		return -EIO;

	return count;
}

static int sm5713_muic_otg_show(struct seq_file *s, void *unused)
{
	struct sm5713_muic *muic = s->private;
	u32 manual = 0, cntl = 0;

	mutex_lock(&muic->lock);
	regmap_read(muic->regmap, SM5713_MUIC_MANUAL_SW, &manual);
	regmap_read(muic->regmap, SM5713_MUIC_CNTL, &cntl);
	mutex_unlock(&muic->lock);

	seq_printf(s, "manual=%d switch=%#04x cntl=%#04x devtype1=%#04x devtype2=%#04x adc=%#04x\n",
		   !!(cntl & SM5713_MUIC_CNTL_MANUAL), manual, cntl,
		   muic->devtype1, muic->devtype2, muic->adc);

	return 0;
}
static int sm5713_muic_otg_open(struct inode *inode, struct file *file)
{
	return single_open(file, sm5713_muic_otg_show, inode->i_private);
}

static const struct file_operations sm5713_muic_otg_fops = {
	.owner		= THIS_MODULE,
	.open		= sm5713_muic_otg_open,
	.read		= seq_read,
	.write		= sm5713_muic_otg_write,
	.llseek		= seq_lseek,
	.release	= single_release,
};

static int sm5713_muic_get_property(struct power_supply *psy,
				    enum power_supply_property psp,
				    union power_supply_propval *val)
{
	struct sm5713_muic *muic = power_supply_get_drvdata(psy);

	switch (psp) {
	case POWER_SUPPLY_PROP_ONLINE:
		val->intval = muic->online;
		break;
	case POWER_SUPPLY_PROP_PRESENT:
		val->intval = muic->online;
		break;
	case POWER_SUPPLY_PROP_USB_TYPE:
		val->intval = muic->usb_type;
		break;
	case POWER_SUPPLY_PROP_CURRENT_MAX:
		if (muic->usb_type == POWER_SUPPLY_USB_TYPE_DCP)
			val->intval = muic->hv_9v ? 1650000 : 1800000;
		else if (muic->usb_type == POWER_SUPPLY_USB_TYPE_CDP)
			val->intval = 1500000;
		else if (muic->usb_type == POWER_SUPPLY_USB_TYPE_SDP)
			val->intval = 500000;
		else
			val->intval = 0;
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_MAX:
		if (muic->usb_type == POWER_SUPPLY_USB_TYPE_UNKNOWN)
			val->intval = 0;
		else
			val->intval = muic->hv_9v ? 9000000 : 5000000;
		break;
	default:
		return -EINVAL;
	}

	return 0;
}

static int sm5713_muic_property_is_writeable(struct power_supply *psy,
					     enum power_supply_property psp)
{
	return 0;
}

static enum power_supply_property sm5713_muic_props[] = {
	POWER_SUPPLY_PROP_ONLINE,
	POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_USB_TYPE,
	POWER_SUPPLY_PROP_CURRENT_MAX,
	POWER_SUPPLY_PROP_VOLTAGE_MAX,
};

static const struct power_supply_desc sm5713_muic_desc = {
	.name		= "sm5713-muic",
	.type		= POWER_SUPPLY_TYPE_USB,
	.properties	= sm5713_muic_props,
	.num_properties	= ARRAY_SIZE(sm5713_muic_props),
	.get_property	= sm5713_muic_get_property,
	.property_is_writeable = sm5713_muic_property_is_writeable,
	.usb_types	= BIT(POWER_SUPPLY_USB_TYPE_UNKNOWN) |
			  BIT(POWER_SUPPLY_USB_TYPE_SDP) |
			  BIT(POWER_SUPPLY_USB_TYPE_DCP) |
			  BIT(POWER_SUPPLY_USB_TYPE_CDP),
};

static const struct regmap_config sm5713_muic_regmap_config = {
	.reg_bits	= 8,
	.val_bits	= 8,
	.max_register	= SM5713_MUIC_CFG1,
};

static int sm5713_muic_probe(struct i2c_client *client)
{
	struct power_supply_config psy_cfg = {};
	struct sm5713_muic *muic;
	u32 id;
	int ret;

	muic = devm_kzalloc(&client->dev, sizeof(*muic), GFP_KERNEL);
	if (!muic)
		return -ENOMEM;

	muic->dev = &client->dev;
	mutex_init(&muic->lock);
	INIT_DELAYED_WORK(&muic->work, sm5713_muic_poll);
	INIT_DELAYED_WORK(&muic->afc_work, sm5713_muic_afc_work);

	muic->regmap = devm_regmap_init_i2c(client,
					    &sm5713_muic_regmap_config);
	if (IS_ERR(muic->regmap))
		return dev_err_probe(&client->dev, PTR_ERR(muic->regmap),
				     "Failed to init register map\n");

	ret = regmap_read(muic->regmap, SM5713_MUIC_DEVICEID, &id);
	if (ret)
		return dev_err_probe(&client->dev, ret,
				     "Failed to read device ID\n");

	dev_info(&client->dev, "SM5713 MUIC, device ID %#04x\n", id);

	psy_cfg.drv_data = muic;
	psy_cfg.fwnode = dev_fwnode(&client->dev);
	muic->psy = devm_power_supply_register(&client->dev, &sm5713_muic_desc,
					       &psy_cfg);
	if (IS_ERR(muic->psy))
		return dev_err_probe(&client->dev, PTR_ERR(muic->psy),
				     "Failed to register power supply\n");

	i2c_set_clientdata(client, muic);
	sm5713_muic_inst = muic;

	debugfs_create_file("otg", 0644, NULL, muic, &sm5713_muic_otg_fops);

	muic->switch_dev = sec_device_create(muic, "switch");
	if (!IS_ERR(muic->switch_dev)) {
		if (device_create_file(muic->switch_dev,
				       &dev_attr_afc_disable))
			dev_warn(&client->dev,
				 "Failed to create afc_disable sysfs\n");
	} else {
		muic->switch_dev = NULL;
	}

	device_init_wakeup(&client->dev, true);

	sm5713_muic_poll(&muic->work.work);
	schedule_delayed_work(&muic->work, SM5713_MUIC_POLL_PERIOD);

	return 0;
}

static int sm5713_muic_suspend(struct device *dev)
{
	struct sm5713_muic *muic = dev_get_drvdata(dev);

	muic->suspended = true;
	cancel_delayed_work_sync(&muic->work);
	cancel_delayed_work_sync(&muic->afc_work);
	return 0;
}

static int sm5713_muic_resume(struct device *dev)
{
	struct sm5713_muic *muic = dev_get_drvdata(dev);

	muic->suspended = false;
	schedule_delayed_work(&muic->work, 0);
	return 0;
}

static DEFINE_SIMPLE_DEV_PM_OPS(sm5713_muic_pm_ops, sm5713_muic_suspend,
				sm5713_muic_resume);

static void sm5713_muic_remove(struct i2c_client *client)
{
	struct sm5713_muic *muic = i2c_get_clientdata(client);

	if (sm5713_muic_inst == muic)
		sm5713_muic_inst = NULL;

	cancel_delayed_work_sync(&muic->work);
	cancel_delayed_work_sync(&muic->afc_work);
	if (muic->online) {
		pm_relax(muic->dev);
		muic->online = false;
	}
	if (muic->switch_dev) {
		device_remove_file(muic->switch_dev, &dev_attr_afc_disable);
		sec_device_destroy(muic->switch_dev->devt);
	}
}

static const struct of_device_id sm5713_muic_of_match[] = {
	{ .compatible = "samsung,sm5713-muic" },
	{ }
};
MODULE_DEVICE_TABLE(of, sm5713_muic_of_match);

static const struct i2c_device_id sm5713_muic_i2c_id[] = {
	{ "sm5713-muic" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, sm5713_muic_i2c_id);

static struct i2c_driver sm5713_muic_driver = {
	.driver = {
		.name = "sm5713-muic",
		.pm = pm_ptr(&sm5713_muic_pm_ops),
		.of_match_table = sm5713_muic_of_match,
	},
	.probe = sm5713_muic_probe,
	.remove = sm5713_muic_remove,
	.id_table = sm5713_muic_i2c_id,
};
module_i2c_driver(sm5713_muic_driver);

MODULE_DESCRIPTION("Silicon Mitus SM5713 MUIC driver");
MODULE_LICENSE("GPL");
