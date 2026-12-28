// SPDX-License-Identifier: GPL-2.0-only

#include <linux/bitops.h>
#include <linux/i2c.h>
#include <linux/iio/consumer.h>
#include <linux/module.h>
#include <linux/pm.h>
#include <linux/power_supply.h>
#include <linux/regmap.h>
#include <linux/sysfs.h>

extern int sm5713_chg_set_charging_enabled(bool enable);
extern bool sm5713_chg_get_charging_enabled(void);

#define SM5713_FG_DEVICE_ID	0x00
#define SM5713_FG_SOC		0x05
#define SM5713_FG_OCV		0x06
#define SM5713_FG_VBAT		0x07
#define SM5713_FG_CURRENT	0x08
#define SM5713_FG_TEMPERATURE	0x09
#define SM5713_FG_SOC_CYCLE	0x0a
#define SM5713_FG_VSYS		0x0b
#define SM5713_FG_USER_RESERV_2	0x1f
#define SM5713_FG_AGING_INFO	0x8b
#define SM5713_FG_AGING_CTRL	0x9c

#define SM5713_FG_VAL_MASK	GENMASK(13, 0)
#define SM5713_FG_SIGN		BIT(15)
#define SM5713_FG_SOC_INT	GENMASK(14, 8)
#define SM5713_FG_SOC_FRAC	GENMASK(7, 0)
#define SM5713_FG_TEMP_DATA	GENMASK(14, 4)
#define SM5713_FG_CYCLE_MASK	GENMASK(9, 0)

struct sm5713_fg {
	struct device *dev;
	struct regmap *regmap;
	struct power_supply *battery;
	struct iio_channel *thm_chan;
	int charge_full_design_uah;
	int voltage_max_design_uv;
	int voltage_min_design_uv;
	bool suspended;
	int last_temp;
	int last_soc;
};

static int sm5713_fg_scale(u32 raw)
{
	return DIV_ROUND_CLOSEST((raw & SM5713_FG_VAL_MASK) * 1000, 2048);
}

static int sm5713_fg_read_soc(struct sm5713_fg *fg, int *decipercent)
{
	unsigned int reg;
	int ret;

	ret = regmap_read(fg->regmap, SM5713_FG_SOC, &reg);
	if (ret)
		return ret;

	if (reg & SM5713_FG_SIGN) {
		*decipercent = 0;
		return 0;
	}

	*decipercent = FIELD_GET(SM5713_FG_SOC_INT, reg) * 10;
	*decipercent += (FIELD_GET(SM5713_FG_SOC_FRAC, reg) * 10) / 256;
	fg->last_soc = *decipercent;

	return 0;
}

static const struct {
	int adc;
	int temp;
} m31_ntc_table[] = {
	{ 306, 900 }, { 400, 800 }, { 555, 700 }, { 647, 650 },
	{ 755, 600 }, { 880, 550 }, { 1022, 500 }, { 1182, 450 },
	{ 1358, 400 }, { 1551, 350 }, { 1770, 300 }, { 2001, 250 },
	{ 2239, 200 }, { 2479, 150 }, { 2705, 100 }, { 2911, 50 },
	{ 3111, 0 }, { 3277, -50 }, { 3413, -100 }, { 3544, -150 },
	{ 3606, -200 },
};

static int sm5713_fg_adc_to_temp(int adc)
{
	size_t i;

	if (adc <= m31_ntc_table[0].adc)
		return m31_ntc_table[0].temp;

	for (i = 0; i < ARRAY_SIZE(m31_ntc_table) - 1; i++) {
		int a0 = m31_ntc_table[i].adc;
		int a1 = m31_ntc_table[i + 1].adc;

		if (adc <= a1) {
			int t0 = m31_ntc_table[i].temp;
			int t1 = m31_ntc_table[i + 1].temp;

			return t0 + DIV_ROUND_CLOSEST((adc - a0) * (t1 - t0),
						      a1 - a0);
		}
	}

	return m31_ntc_table[ARRAY_SIZE(m31_ntc_table) - 1].temp;
}

static int sm5713_fg_read_temp(struct sm5713_fg *fg, int *decidegc)
{
	unsigned int reg;
	int adc, ret;

	if (READ_ONCE(fg->suspended)) {
		*decidegc = fg->last_temp;
		return 0;
	}

	if (fg->thm_chan && iio_read_channel_raw(fg->thm_chan, &adc) >= 0) {
		*decidegc = sm5713_fg_adc_to_temp(adc);
		fg->last_temp = *decidegc;
		return 0;
	}

	ret = regmap_read(fg->regmap, SM5713_FG_TEMPERATURE, &reg);
	if (ret)
		return ret;

	*decidegc = DIV_ROUND_CLOSEST(FIELD_GET(SM5713_FG_TEMP_DATA, reg) * 10, 16);
	if (reg & SM5713_FG_SIGN)
		*decidegc = -*decidegc;
	fg->last_temp = *decidegc;

	return 0;
}

static int sm5713_fg_read_soh(struct sm5713_fg *fg)
{
	unsigned int ctrl = 0, info = 0, pre_soh = 0;
	int soh;

	if (regmap_read(fg->regmap, SM5713_FG_AGING_CTRL, &ctrl) ||
	    regmap_read(fg->regmap, SM5713_FG_AGING_INFO, &info) ||
	    regmap_read(fg->regmap, SM5713_FG_USER_RESERV_2, &pre_soh))
		return 100;

	if (ctrl & 0x0200)
		soh = ((info & 0x007f) * 100) / 128 + 2;
	else
		soh = pre_soh & 0x007f;

	if (soh > 100 || soh <= 10)
		soh = 100;

	return soh;
}

static int sm5713_fg_get_charger_prop(enum power_supply_property psp, int *out)
{
	struct power_supply *chg;
	union power_supply_propval val;
	int ret;

	chg = power_supply_get_by_name("sm5713-charger");
	if (!chg)
		return -ENODEV;

	ret = power_supply_get_property(chg, psp, &val);
	power_supply_put(chg);
	if (!ret)
		*out = val.intval;

	return ret;
}

static int sm5713_fg_get_property(struct power_supply *psy,
				  enum power_supply_property psp,
				  union power_supply_propval *val)
{
	struct sm5713_fg *fg = power_supply_get_drvdata(psy);
	unsigned int reg;
	int value;
	int ret;

	if (READ_ONCE(fg->suspended)) {
		switch (psp) {
		case POWER_SUPPLY_PROP_TEMP:
			val->intval = fg->last_temp;
			return 0;
		case POWER_SUPPLY_PROP_CAPACITY:
			val->intval = clamp(fg->last_soc / 10, 0, 100);
			return 0;
		case POWER_SUPPLY_PROP_PRESENT:
			val->intval = 1;
			return 0;
		case POWER_SUPPLY_PROP_TECHNOLOGY:
			val->intval = POWER_SUPPLY_TECHNOLOGY_LION;
			return 0;
		case POWER_SUPPLY_PROP_STATUS:
			val->intval = POWER_SUPPLY_STATUS_DISCHARGING;
			return 0;
		case POWER_SUPPLY_PROP_HEALTH:
			val->intval = POWER_SUPPLY_HEALTH_GOOD;
			return 0;
		default:
			return -EAGAIN;
		}
	}

	switch (psp) {
	case POWER_SUPPLY_PROP_STATUS:
		ret = sm5713_fg_get_charger_prop(POWER_SUPPLY_PROP_STATUS,
						 &value);
		if (ret) {
			val->intval = POWER_SUPPLY_STATUS_DISCHARGING;
			return 0;
		}
		if (value == POWER_SUPPLY_STATUS_CHARGING ||
		    value == POWER_SUPPLY_STATUS_NOT_CHARGING) {
			int soc = 0;

			if (!sm5713_fg_read_soc(fg, &soc) && soc >= 1000)
				value = POWER_SUPPLY_STATUS_FULL;
		}
		val->intval = value;
		return 0;
	case POWER_SUPPLY_PROP_HEALTH:
		ret = sm5713_fg_read_temp(fg, &value);
		if (!ret) {
			if (value >= 500) {
				val->intval = POWER_SUPPLY_HEALTH_OVERHEAT;
				return 0;
			}
			if (value <= 0) {
				val->intval = POWER_SUPPLY_HEALTH_COLD;
				return 0;
			}
		}
		if (!sm5713_fg_get_charger_prop(POWER_SUPPLY_PROP_HEALTH,
						&value))
			val->intval = value;
		else
			val->intval = POWER_SUPPLY_HEALTH_GOOD;
		return 0;
	case POWER_SUPPLY_PROP_PRESENT:
		val->intval = 1;
		return 0;
	case POWER_SUPPLY_PROP_TECHNOLOGY:
		val->intval = POWER_SUPPLY_TECHNOLOGY_LION;
		return 0;
	case POWER_SUPPLY_PROP_CAPACITY:
		ret = sm5713_fg_read_soc(fg, &value);
		if (ret)
			return ret;
		val->intval = clamp(value / 10, 0, 100);
		return 0;
	case POWER_SUPPLY_PROP_CAPACITY_LEVEL:
		ret = sm5713_fg_read_soc(fg, &value);
		if (ret)
			return ret;
		value /= 10;
		if (value >= 100)
			val->intval = POWER_SUPPLY_CAPACITY_LEVEL_FULL;
		else if (value >= 80)
			val->intval = POWER_SUPPLY_CAPACITY_LEVEL_HIGH;
		else if (value >= 20)
			val->intval = POWER_SUPPLY_CAPACITY_LEVEL_NORMAL;
		else if (value > 0)
			val->intval = POWER_SUPPLY_CAPACITY_LEVEL_LOW;
		else
			val->intval = POWER_SUPPLY_CAPACITY_LEVEL_CRITICAL;
		return 0;
	case POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN:
		val->intval = fg->charge_full_design_uah;
		return 0;
	case POWER_SUPPLY_PROP_CHARGE_FULL:
		val->intval = div_s64((s64)fg->charge_full_design_uah *
				      sm5713_fg_read_soh(fg), 100);
		return 0;
	case POWER_SUPPLY_PROP_CHARGE_COUNTER: {
		int charge_full;

		ret = sm5713_fg_read_soc(fg, &value);
		if (ret)
			return ret;
		charge_full = div_s64((s64)fg->charge_full_design_uah *
				      sm5713_fg_read_soh(fg), 100);
		val->intval = div_s64((s64)clamp(value, 0, 1000) *
				      charge_full, 1000);
		return 0;
	}
	case POWER_SUPPLY_PROP_VOLTAGE_MAX_DESIGN:
		val->intval = fg->voltage_max_design_uv;
		return 0;
	case POWER_SUPPLY_PROP_VOLTAGE_MIN_DESIGN:
		val->intval = fg->voltage_min_design_uv;
		return 0;
	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		ret = regmap_read(fg->regmap, SM5713_FG_VBAT, &reg);
		if (ret)
			return ret;
		val->intval = sm5713_fg_scale(reg) * 1000;
		return 0;
	case POWER_SUPPLY_PROP_VOLTAGE_OCV:
		ret = regmap_read(fg->regmap, SM5713_FG_OCV, &reg);
		if (ret)
			return ret;
		val->intval = sm5713_fg_scale(reg) * 1000;
		return 0;
	case POWER_SUPPLY_PROP_CURRENT_NOW:
		ret = regmap_read(fg->regmap, SM5713_FG_CURRENT, &reg);
		if (ret)
			return ret;
		value = sm5713_fg_scale(reg);
		if (reg & SM5713_FG_SIGN)
			value = -value;
		val->intval = value * 1000;
		return 0;
	case POWER_SUPPLY_PROP_TEMP:
		ret = sm5713_fg_read_temp(fg, &value);
		if (ret)
			return ret;
		val->intval = value;
		return 0;
	case POWER_SUPPLY_PROP_CYCLE_COUNT:
		ret = regmap_read(fg->regmap, SM5713_FG_SOC_CYCLE, &reg);
		if (ret)
			return ret;
		val->intval = reg & SM5713_FG_CYCLE_MASK;
		return 0;
	default:
		return -EINVAL;
	}
}

static enum power_supply_property sm5713_fg_props[] = {
	POWER_SUPPLY_PROP_STATUS,
	POWER_SUPPLY_PROP_HEALTH,
	POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_TECHNOLOGY,
	POWER_SUPPLY_PROP_CAPACITY,
	POWER_SUPPLY_PROP_CAPACITY_LEVEL,
	POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN,
	POWER_SUPPLY_PROP_CHARGE_FULL,
	POWER_SUPPLY_PROP_CHARGE_COUNTER,
	POWER_SUPPLY_PROP_VOLTAGE_MAX_DESIGN,
	POWER_SUPPLY_PROP_VOLTAGE_MIN_DESIGN,
	POWER_SUPPLY_PROP_VOLTAGE_NOW,
	POWER_SUPPLY_PROP_VOLTAGE_OCV,
	POWER_SUPPLY_PROP_CURRENT_NOW,
	POWER_SUPPLY_PROP_TEMP,
	POWER_SUPPLY_PROP_CYCLE_COUNT,
};

static const struct power_supply_desc sm5713_fg_desc = {
	.name			= "battery",
	.type			= POWER_SUPPLY_TYPE_BATTERY,
	.properties		= sm5713_fg_props,
	.num_properties		= ARRAY_SIZE(sm5713_fg_props),
	.get_property		= sm5713_fg_get_property,
};

static ssize_t charging_enabled_show(struct device *dev,
				     struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n", sm5713_chg_get_charging_enabled() ? 1 : 0);
}

static ssize_t charging_enabled_store(struct device *dev,
				      struct device_attribute *attr,
				      const char *buf, size_t count)
{
	bool enable;
	int ret;

	ret = kstrtobool(buf, &enable);
	if (ret)
		return ret;

	ret = sm5713_chg_set_charging_enabled(enable);
	if (ret)
		return ret;

	return count;
}

static struct device_attribute dev_attr_charging_enabled =
	__ATTR(charging_enabled, 0664, charging_enabled_show, charging_enabled_store);

static struct attribute *sm5713_fg_attrs[] = {
	&dev_attr_charging_enabled.attr,
	NULL,
};

static const struct attribute_group sm5713_fg_attr_group = {
	.attrs = sm5713_fg_attrs,
};

static const struct regmap_config sm5713_fg_regmap_config = {
	.reg_bits		= 8,
	.val_bits		= 16,
	.val_format_endian	= REGMAP_ENDIAN_LITTLE,
	.max_register		= SM5713_FG_AGING_CTRL,
};

static int sm5713_fg_probe(struct i2c_client *client)
{
	struct power_supply_config psy_cfg = {};
	struct device *dev = &client->dev;
	struct sm5713_fg *fg;
	unsigned int id;
	int ret;

	fg = devm_kzalloc(dev, sizeof(*fg), GFP_KERNEL);
	if (!fg)
		return -ENOMEM;

	fg->dev = dev;
	fg->thm_chan = devm_iio_channel_get(dev, "bat-thm");
	if (IS_ERR(fg->thm_chan)) {
		if (PTR_ERR(fg->thm_chan) == -EPROBE_DEFER)
			return -EPROBE_DEFER;
		fg->thm_chan = NULL;
	}

	fg->regmap = devm_regmap_init_i2c(client, &sm5713_fg_regmap_config);
	if (IS_ERR(fg->regmap))
		return dev_err_probe(dev, PTR_ERR(fg->regmap),
				     "failed to initialise regmap\n");

	ret = regmap_read(fg->regmap, SM5713_FG_DEVICE_ID, &id);
	if (ret)
		return dev_err_probe(dev, ret, "failed to read device ID\n");
	if (id == 0 || id == 0xff || id == 0xffff)
		return dev_err_probe(dev, -ENODEV, "bad device ID 0x%x\n", id);

	struct power_supply_battery_info *bat_info;

	fg->charge_full_design_uah = 6000000;
	fg->voltage_max_design_uv = 4400000;
	fg->voltage_min_design_uv = 3400000;
	fg->last_temp = 250;
	fg->last_soc = 500;
	i2c_set_clientdata(client, fg);

	psy_cfg.drv_data = fg;
	psy_cfg.fwnode = dev_fwnode(dev);
	fg->battery = devm_power_supply_register(dev, &sm5713_fg_desc, &psy_cfg);
	if (IS_ERR(fg->battery))
		return dev_err_probe(dev, PTR_ERR(fg->battery),
				     "failed to register battery\n");

	ret = devm_device_add_group(&fg->battery->dev, &sm5713_fg_attr_group);
	if (ret)
		dev_warn(dev, "failed to add battery sysfs group: %d\n", ret);

	if (!power_supply_get_battery_info(fg->battery, &bat_info)) {
		if (bat_info->charge_full_design_uah > 0)
			fg->charge_full_design_uah = bat_info->charge_full_design_uah;
		if (bat_info->voltage_max_design_uv > 0)
			fg->voltage_max_design_uv = bat_info->voltage_max_design_uv;
		if (bat_info->voltage_min_design_uv > 0)
			fg->voltage_min_design_uv = bat_info->voltage_min_design_uv;
		power_supply_put_battery_info(fg->battery, bat_info);
	}

	dev_info(dev, "SM5713 fuel gauge (device ID 0x%x)\n", id);

	return 0;
}

static const struct of_device_id sm5713_fg_of_match[] = {
	{ .compatible = "siliconmitus,sm5713-fuelgauge" },
	{  }
};
MODULE_DEVICE_TABLE(of, sm5713_fg_of_match);

static const struct i2c_device_id sm5713_fg_i2c_id[] = {
	{ "sm5713-fuelgauge" },
	{  }
};
MODULE_DEVICE_TABLE(i2c, sm5713_fg_i2c_id);

static int sm5713_fg_prepare(struct device *dev)
{
	struct sm5713_fg *fg = dev_get_drvdata(dev);

	if (fg)
		WRITE_ONCE(fg->suspended, true);
	return 0;
}

static void sm5713_fg_complete(struct device *dev)
{
	struct sm5713_fg *fg = dev_get_drvdata(dev);

	if (fg)
		WRITE_ONCE(fg->suspended, false);
}

static const struct dev_pm_ops sm5713_fg_pm_ops = {
	.prepare = sm5713_fg_prepare,
	.complete = sm5713_fg_complete,
};

static struct i2c_driver sm5713_fg_driver = {
	.driver = {
		.name		= "sm5713-fuelgauge",
		.pm		= pm_ptr(&sm5713_fg_pm_ops),
		.of_match_table	= sm5713_fg_of_match,
	},
	.probe		= sm5713_fg_probe,
	.id_table	= sm5713_fg_i2c_id,
};
module_i2c_driver(sm5713_fg_driver);

MODULE_AUTHOR("Bao Anh <baoanh@example.com>");
MODULE_DESCRIPTION("Silicon Mitus SM5713 fuel gauge driver");
MODULE_LICENSE("GPL");
