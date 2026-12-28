// SPDX-License-Identifier: GPL-2.0-only

#include <linux/completion.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/input/mt.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/regulator/consumer.h>
#include <linux/sec_class.h>
#include <linux/sysfs.h>

#define MIP_R0_INFO			0x01
#define MIP_R1_INFO_PRODUCT_NAME	0x00

#define MIP_R0_EVENT			0x02
#define MIP_R1_EVENT_FORMAT		0x04
#define MIP_R1_EVENT_PACKET_INFO	0x10
#define MIP_R1_EVENT_PACKET_DATA	0x11

#define MIP_R0_CTRL			0x06
#define MIP_R1_CTRL_POWER_STATE		0x13
#define MIP_R1_CTRL_GLOVE_MODE		0x1A

#define MIP_LIB_ADDR_START		0xA000
#define MIP_LIB_ADDR_END		0xA3FF
#define MIP_LIB_ADDR_SYNC		0x0631

#define SPONGE_AOD_ENABLE_OFFSET	0x00
#define MMS_MODE_SPONGE_DOUBLETAP_TO_WAKEUP	BIT(5)

#define MIP_ALERT_SPONGE_GESTURE	0xF1
#define MMS_GESTURE_CODE_DOUBLE_TAP	0x01
#define MMS_GESTURE_ID_DOUBLETAP_TO_WAKEUP	0x01

#define TO_TOUCH_MODE			0
#define TO_LOWPOWER_MODE		1

#define MSS100_MAX_FINGERS		10
#define MSS100_EVENT_SIZE		16
#define MSS100_MAX_PACKET_BYTES		(MSS100_MAX_FINGERS * MSS100_EVENT_SIZE)

#define EVENT_FORMAT_WITH_PRESSURE_2BYTE	8
#define EVENT_FORMAT_16BYTE			10

#define MSS100_ACTION_NONE		0
#define MSS100_ACTION_PRESS		1
#define MSS100_ACTION_MOVE		2
#define MSS100_ACTION_RELEASE		3

struct mss100_ts {
	struct i2c_client *client;
	struct input_dev *input;
	struct device *tsp_dev;
	struct gpio_desc *vdd_gpio;
	struct regulator *vdd;
	struct mutex lock;
	struct completion resume_done;
	u32 max_x;
	u32 max_y;
	u16 event_format;
	u8 event_size;
	u8 event_size_type;
	u8 lowpower_flag;
	bool enabled;
	bool glove_mode;
	bool aot_enable;
	bool ear_detect;
	bool lp_mode;
	bool irq_wake;
	int cmd_state;
	char cmd_result[128];
};

enum {
	SEC_CMD_STATUS_WAITING = 0,
	SEC_CMD_STATUS_RUNNING,
	SEC_CMD_STATUS_OK,
	SEC_CMD_STATUS_FAIL,
	SEC_CMD_STATUS_NOT_APPLICABLE,
};

static int mss100_i2c_write(struct i2c_client *client, const u8 *buf, size_t len)
{
	struct i2c_msg msg = {
		.addr = client->addr,
		.flags = 0,
		.len = len,
		.buf = (u8 *)buf,
	};
	int ret;

	ret = i2c_transfer(client->adapter, &msg, 1);
	if (ret == 1)
		return 0;
	return ret < 0 ? ret : -EIO;
}

static int mss100_i2c_read(struct i2c_client *client, u8 r0, u8 r1,
			   u8 *buf, size_t len)
{
	u8 cmd[2] = { r0, r1 };
	struct i2c_msg msgs[2] = {
		{
			.addr = client->addr,
			.flags = 0,
			.len = sizeof(cmd),
			.buf = cmd,
		}, {
			.addr = client->addr,
			.flags = I2C_M_RD,
			.len = len,
			.buf = buf,
		},
	};
	int ret = -EIO;
	int retry;

	for (retry = 0; retry < 3; retry++) {
		ret = i2c_transfer(client->adapter, msgs, ARRAY_SIZE(msgs));
		if (ret == ARRAY_SIZE(msgs))
			return 0;
		if (ret >= 0)
			ret = -EIO;
	}

	return ret;
}

static void mss100_clear_input(struct mss100_ts *ts)
{
	int i;

	for (i = 0; i < MSS100_MAX_FINGERS; i++) {
		input_mt_slot(ts->input, i);
		input_mt_report_slot_state(ts->input, MT_TOOL_FINGER, false);
	}
	input_mt_sync_frame(ts->input);
	input_sync(ts->input);
}

static int mss100_sponge_write_sync(struct mss100_ts *ts, u16 addr,
				    const u8 *buf, u8 len)
{
	u16 mip4_addr = MIP_LIB_ADDR_START + addr;
	u8 sync_buf[3] = {
		(u8)((MIP_LIB_ADDR_SYNC >> 8) & 0xFF),
		(u8)(MIP_LIB_ADDR_SYNC & 0xFF),
		1,
	};
	u8 *wbuf;
	int ret;

	if (mip4_addr > MIP_LIB_ADDR_END || mip4_addr + len > MIP_LIB_ADDR_END + 1)
		return -EINVAL;

	wbuf = kmalloc(2 + len, GFP_KERNEL);
	if (!wbuf)
		return -ENOMEM;

	wbuf[0] = (u8)((mip4_addr >> 8) & 0xFF);
	wbuf[1] = (u8)(mip4_addr & 0xFF);
	memcpy(&wbuf[2], buf, len);

	ret = mss100_i2c_write(ts->client, wbuf, 2 + len);
	kfree(wbuf);
	if (ret)
		return ret;

	return mss100_i2c_write(ts->client, sync_buf, sizeof(sync_buf));
}

static int mss100_set_power_state(struct mss100_ts *ts, u8 mode)
{
	u8 wbuf[3] = { MIP_R0_CTRL, MIP_R1_CTRL_POWER_STATE, mode };
	u8 rbuf = 0;
	int ret;

	ret = mss100_i2c_write(ts->client, wbuf, sizeof(wbuf));
	if (ret)
		return ret;

	msleep(20);

	ret = mss100_i2c_read(ts->client, MIP_R0_CTRL, MIP_R1_CTRL_POWER_STATE,
			      &rbuf, 1);
	if (ret)
		return ret;

	if (rbuf != mode) {
		dev_warn(&ts->client->dev,
			 "power state mismatch: wanted %u got 0x%02x\n",
			 mode, rbuf);
		return -EIO;
	}

	return 0;
}

static void mss100_update_irq_wake(struct mss100_ts *ts, bool enable)
{
	if (ts->client->irq <= 0 || !device_may_wakeup(&ts->client->dev))
		return;

	if (enable && !ts->irq_wake) {
		enable_irq_wake(ts->client->irq);
		ts->irq_wake = true;
	} else if (!enable && ts->irq_wake) {
		disable_irq_wake(ts->client->irq);
		ts->irq_wake = false;
	}
}

static int mss100_set_lp_mode(struct mss100_ts *ts, bool enter)
{
	int ret;

	if (enter) {
		ret = mss100_sponge_write_sync(ts, SPONGE_AOD_ENABLE_OFFSET,
					       &ts->lowpower_flag, 1);
		if (ret)
			dev_warn(&ts->client->dev,
				 "sponge AOD write failed: %d\n", ret);

		ret = mss100_set_power_state(ts, TO_LOWPOWER_MODE);
		if (ret)
			dev_warn(&ts->client->dev,
				 "enter LP mode failed: %d\n", ret);

		mss100_clear_input(ts);
		mss100_update_irq_wake(ts, true);
		WRITE_ONCE(ts->lp_mode, true);
		return ret;
	}

	mss100_update_irq_wake(ts, false);
	WRITE_ONCE(ts->lp_mode, false);
	ret = mss100_set_power_state(ts, TO_TOUCH_MODE);
	if (ret)
		dev_warn(&ts->client->dev,
			 "exit LP mode failed: %d\n", ret);
	mss100_clear_input(ts);
	return ret;
}

static void mss100_drain_lp_gesture(struct mss100_ts *ts)
{
	u8 info = 0;
	u8 buf[MSS100_MAX_PACKET_BYTES];
	unsigned int sz;
	int ret;

	ret = mss100_i2c_read(ts->client, MIP_R0_EVENT,
			      MIP_R1_EVENT_PACKET_INFO, &info, 1);
	if (ret || !(info >> 7))
		return;

	sz = info & 0x7f;
	if (!sz || sz > sizeof(buf))
		return;

	ret = mss100_i2c_read(ts->client, MIP_R0_EVENT,
			      MIP_R1_EVENT_PACKET_DATA, buf, sz);
	if (ret)
		return;

	dev_info(&ts->client->dev,
		 "LPM alert sz=%u b0=0x%02x b1=0x%02x b2=0x%02x b3=0x%02x\n",
		 sz, buf[0], sz > 1 ? buf[1] : 0, sz > 2 ? buf[2] : 0,
		 sz > 3 ? buf[3] : 0);

	if (sz >= 4 && buf[0] == MIP_ALERT_SPONGE_GESTURE && buf[1] == 2) {
		u8 s_feature = (buf[2] >> 6) & 0x03;
		u8 gesture_type = (buf[2] >> 2) & 0x0F;
		u8 gesture_id = buf[3];

		if (s_feature &&
		    gesture_type == MMS_GESTURE_CODE_DOUBLE_TAP &&
		    gesture_id == MMS_GESTURE_ID_DOUBLETAP_TO_WAKEUP) {
			dev_info(&ts->client->dev, "DT2W wakeup event\n");
			input_report_key(ts->input, KEY_WAKEUP, 1);
			input_sync(ts->input);
			input_report_key(ts->input, KEY_WAKEUP, 0);
			input_sync(ts->input);
		}
	}
}

static irqreturn_t mss100_irq_handler(int irq, void *dev_id)
{
	struct mss100_ts *ts = dev_id;
	u8 info = 0;
	u8 buf[MSS100_MAX_PACKET_BYTES];
	u8 category;
	unsigned int sz;
	int i, ret;

	if (READ_ONCE(ts->lp_mode)) {
		pm_wakeup_event(&ts->client->dev, 1000);
		ret = wait_for_completion_interruptible_timeout(&ts->resume_done,
							       msecs_to_jiffies(500));
		if (ret <= 0) {
			dev_warn_ratelimited(&ts->client->dev,
					     "LPM resume wait failed: %d\n", ret);
			return IRQ_HANDLED;
		}
		/* If resume() already drained the LPM packet and exited LPM, stop here. */
		if (!READ_ONCE(ts->lp_mode))
			return IRQ_HANDLED;
	}

	ret = mss100_i2c_read(ts->client, MIP_R0_EVENT,
			      MIP_R1_EVENT_PACKET_INFO, &info, 1);
	if (ret) {
		dev_warn_ratelimited(&ts->client->dev,
				     "event info read failed: %d\n", ret);
		return IRQ_HANDLED;
	}

	category = (info >> 7) & 0x1;
	sz = info & 0x7f;
	if (ts->event_size_type == 1 && category == 0)
		sz *= ts->event_size;
	if (!sz || sz > sizeof(buf)) {
		dev_warn_ratelimited(&ts->client->dev,
				     "bad event packet info=0x%02x sz=%u\n",
				     info, sz);
		mss100_i2c_read(ts->client, MIP_R0_EVENT,
				MIP_R1_EVENT_PACKET_DATA, buf, sizeof(buf));
		mss100_clear_input(ts);
		return IRQ_HANDLED;
	}

	ret = mss100_i2c_read(ts->client, MIP_R0_EVENT,
			      MIP_R1_EVENT_PACKET_DATA, buf, sz);
	if (ret) {
		dev_warn_ratelimited(&ts->client->dev,
				     "event data read failed: %d sz=%u\n",
				     ret, sz);
		return IRQ_HANDLED;
	}
	if (category != 0) {
		dev_info(&ts->client->dev,
			 "alert sz=%u b0=0x%02x b1=0x%02x b2=0x%02x b3=0x%02x\n",
			 sz, buf[0], sz > 1 ? buf[1] : 0, sz > 2 ? buf[2] : 0,
			 sz > 3 ? buf[3] : 0);
		if (sz >= 4 && buf[0] == MIP_ALERT_SPONGE_GESTURE && buf[1] == 2) {
			u8 s_feature = (buf[2] >> 6) & 0x03;
			u8 gesture_type = (buf[2] >> 2) & 0x0F;
			u8 gesture_id = buf[3];

			if (s_feature &&
			    gesture_type == MMS_GESTURE_CODE_DOUBLE_TAP &&
			    gesture_id == MMS_GESTURE_ID_DOUBLETAP_TO_WAKEUP) {
				dev_info(&ts->client->dev, "DT2W wakeup event\n");
				input_report_key(ts->input, KEY_WAKEUP, 1);
				input_sync(ts->input);
				input_report_key(ts->input, KEY_WAKEUP, 0);
				input_sync(ts->input);
			}
		}
		return IRQ_HANDLED;
	}

	for (i = 0; i + ts->event_size <= sz; i += ts->event_size) {
		const u8 *p = &buf[i];
		int type, id, state, x, y, z, major, minor;

		if (ts->event_format == EVENT_FORMAT_WITH_PRESSURE_2BYTE) {
			type = (p[0] & 0xf0) >> 4;
			if (type != 1)
				continue;
			id = (p[0] & 0x0f) - 1;
			state = (p[1] & 0x01) ? MSS100_ACTION_PRESS :
						MSS100_ACTION_RELEASE;
			x = ((p[2] & 0x0f) << 8) | p[3];
			y = (((p[2] >> 4) & 0x0f) << 8) | p[4];
			z = min_t(int, (p[6] << 8) | p[5], 255);
			major = p[10];
			minor = p[11];
		} else {
			type = p[0] & 0x03;
			if (type != 1)
				continue;
			id = ((p[0] >> 2) & 0x0f) - 1;
			state = p[0] >> 6;
			if (state == MSS100_ACTION_NONE)
				continue;
			x = (p[1] << 4) | ((p[3] >> 4) & 0x0f);
			y = (p[2] << 4) | (p[3] & 0x0f);
			major = p[4];
			minor = p[5];
			z = p[6] & 0x3f;
		}

		if (id < 0 || id >= MSS100_MAX_FINGERS)
			continue;

		input_mt_slot(ts->input, id);
		if (state == MSS100_ACTION_RELEASE) {
			input_mt_report_slot_state(ts->input, MT_TOOL_FINGER,
						   false);
			continue;
		}

		input_mt_report_slot_state(ts->input, MT_TOOL_FINGER, true);
		input_report_abs(ts->input, ABS_MT_POSITION_X, x);
		input_report_abs(ts->input, ABS_MT_POSITION_Y, y);
		input_report_abs(ts->input, ABS_MT_TOUCH_MAJOR, major);
		input_report_abs(ts->input, ABS_MT_TOUCH_MINOR, minor);
		input_report_abs(ts->input, ABS_MT_PRESSURE, z);
	}

	input_mt_sync_frame(ts->input);
	input_sync(ts->input);

	return IRQ_HANDLED;
}

static ssize_t enabled_show(struct device *dev,
			    struct device_attribute *attr, char *buf)
{
	struct mss100_ts *ts = dev_get_drvdata(dev->parent);
	bool enabled;

	mutex_lock(&ts->lock);
	enabled = ts->enabled;
	mutex_unlock(&ts->lock);

	return sysfs_emit(buf, "%d\n", enabled ? 1 : 0);
}

static ssize_t enabled_store(struct device *dev,
			     struct device_attribute *attr,
			     const char *buf, size_t count)
{
	struct mss100_ts *ts = dev_get_drvdata(dev->parent);
	bool enable;
	int ret;

	ret = kstrtobool(buf, &enable);
	if (ret)
		return ret;

	mutex_lock(&ts->lock);
	if (enable != ts->enabled) {
		if (enable) {
			if (ts->lp_mode)
				mss100_set_lp_mode(ts, false);
			else if (ts->client->irq > 0)
				enable_irq(ts->client->irq);
		} else {
			if (ts->aot_enable) {
				mss100_set_lp_mode(ts, true);
			} else if (ts->client->irq > 0) {
				disable_irq(ts->client->irq);
				mss100_clear_input(ts);
			}
		}
		ts->enabled = enable;
	}
	mutex_unlock(&ts->lock);

	return count;
}

static DEVICE_ATTR(enabled, 0664, enabled_show, enabled_store);

static ssize_t cmd_store(struct device *dev, struct device_attribute *attr,
			 const char *buf, size_t count)
{
	struct mss100_ts *ts = dev_get_drvdata(dev);
	char cmd[128];
	char *sep;
	int param = 0;

	strscpy(cmd, buf, sizeof(cmd));
	strim(cmd);
	sep = strchr(cmd, ',');
	if (sep) {
		*sep++ = '\0';
		if (kstrtoint(sep, 10, &param))
			param = 0;
	}

	mutex_lock(&ts->lock);
	if (!strcmp(cmd, "glove_mode")) {
		u8 wbuf[3] = { MIP_R0_CTRL, MIP_R1_CTRL_GLOVE_MODE,
			       param ? 1 : 0 };

		if (mss100_i2c_write(ts->client, wbuf, sizeof(wbuf)) == 0) {
			ts->glove_mode = !!param;
			ts->cmd_state = SEC_CMD_STATUS_OK;
			snprintf(ts->cmd_result, sizeof(ts->cmd_result),
				 "glove_mode:OK\n");
		} else {
			ts->cmd_state = SEC_CMD_STATUS_FAIL;
			snprintf(ts->cmd_result, sizeof(ts->cmd_result),
				 "glove_mode:NG\n");
		}
	} else if (!strcmp(cmd, "aot_enable")) {
		bool en = !!param;
		u8 flag = ts->lowpower_flag;

		if (en)
			flag |= MMS_MODE_SPONGE_DOUBLETAP_TO_WAKEUP;
		else
			flag &= ~MMS_MODE_SPONGE_DOUBLETAP_TO_WAKEUP;

		if (mss100_sponge_write_sync(ts, SPONGE_AOD_ENABLE_OFFSET,
					     &flag, 1) == 0) {
			ts->lowpower_flag = flag;
			ts->aot_enable = en;
			ts->cmd_state = SEC_CMD_STATUS_OK;
			snprintf(ts->cmd_result, sizeof(ts->cmd_result),
				 "aot_enable:OK\n");
		} else {
			ts->cmd_state = SEC_CMD_STATUS_FAIL;
			snprintf(ts->cmd_result, sizeof(ts->cmd_result),
				 "aot_enable:NG\n");
		}
	} else if (!strcmp(cmd, "ear_detect_enable")) {
		ts->ear_detect = !!param;
		ts->cmd_state = SEC_CMD_STATUS_OK;
		snprintf(ts->cmd_result, sizeof(ts->cmd_result),
			 "ear_detect_enable:OK\n");
	} else {
		ts->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
		snprintf(ts->cmd_result, sizeof(ts->cmd_result),
			 "%s:NA\n", cmd);
	}
	mutex_unlock(&ts->lock);

	return count;
}

static ssize_t cmd_status_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	struct mss100_ts *ts = dev_get_drvdata(dev);
	static const char * const state_str[] = {
		[SEC_CMD_STATUS_WAITING] = "WAITING",
		[SEC_CMD_STATUS_RUNNING] = "RUNNING",
		[SEC_CMD_STATUS_OK] = "OK",
		[SEC_CMD_STATUS_FAIL] = "FAIL",
		[SEC_CMD_STATUS_NOT_APPLICABLE] = "NOT_APPLICABLE",
	};
	int state;

	mutex_lock(&ts->lock);
	state = ts->cmd_state;
	mutex_unlock(&ts->lock);

	if (state < 0 || state >= ARRAY_SIZE(state_str))
		state = SEC_CMD_STATUS_WAITING;

	return sysfs_emit(buf, "%s\n", state_str[state]);
}

static ssize_t cmd_result_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	struct mss100_ts *ts = dev_get_drvdata(dev);
	ssize_t ret;

	mutex_lock(&ts->lock);
	ret = sysfs_emit(buf, "%s", ts->cmd_result);
	mutex_unlock(&ts->lock);

	return ret;
}

static ssize_t cmd_list_show(struct device *dev,
			     struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf,
			 "++factory command list++\n"
			 "glove_mode\n"
			 "aot_enable\n"
			 "ear_detect_enable\n");
}

static DEVICE_ATTR(cmd, 0664, NULL, cmd_store);
static DEVICE_ATTR_RO(cmd_status);
static DEVICE_ATTR_RO(cmd_result);
static DEVICE_ATTR_RO(cmd_list);

static struct attribute *mss100_sec_attrs[] = {
	&dev_attr_cmd.attr,
	&dev_attr_cmd_status.attr,
	&dev_attr_cmd_result.attr,
	&dev_attr_cmd_list.attr,
	NULL,
};

static const struct attribute_group mss100_sec_attr_group = {
	.attrs = mss100_sec_attrs,
};

static int mss100_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct mss100_ts *ts;
	u32 xy[2] = { 4095, 4095 };
	u32 ev_fmt = EVENT_FORMAT_WITH_PRESSURE_2BYTE;
	char name[17] = {};
	int ret;

	ts = devm_kzalloc(dev, sizeof(*ts), GFP_KERNEL);
	if (!ts)
		return -ENOMEM;

	ts->client = client;
	i2c_set_clientdata(client, ts);

	ts->vdd_gpio = devm_gpiod_get_optional(dev, "vdd", GPIOD_OUT_HIGH);
	if (IS_ERR(ts->vdd_gpio))
		return dev_err_probe(dev, PTR_ERR(ts->vdd_gpio),
				     "failed to get vdd gpio\n");

	ts->vdd = devm_regulator_get_optional(dev, "vdd");
	if (IS_ERR(ts->vdd)) {
		if (PTR_ERR(ts->vdd) != -ENODEV)
			return PTR_ERR(ts->vdd);
		ts->vdd = NULL;
	} else {
		ret = regulator_enable(ts->vdd);
		if (ret)
			return ret;
	}

	if (ts->vdd_gpio || ts->vdd)
		msleep(50);

	ret = mss100_i2c_read(client, MIP_R0_INFO, MIP_R1_INFO_PRODUCT_NAME,
			      (u8 *)name, 16);
	if (ret)
		return dev_err_probe(dev, ret, "failed to probe MSS100\n");

	of_property_read_u32_array(dev->of_node, "melfas,max_x_y", xy,
				   ARRAY_SIZE(xy));
	ts->max_x = xy[0];
	ts->max_y = xy[1];

	of_property_read_u32(dev->of_node, "melfas,event-format", &ev_fmt);
	ts->event_format = ev_fmt;
	ts->event_size = (ev_fmt == EVENT_FORMAT_16BYTE) ? 16 : 12;
	ts->event_size_type = 0;

	ts->input = devm_input_allocate_device(dev);
	if (!ts->input)
		return -ENOMEM;

	ts->input->name = "Melfas MSS100 Touchscreen";
	ts->input->id.bustype = BUS_I2C;
	ts->input->dev.parent = dev;

	input_set_capability(ts->input, EV_KEY, KEY_WAKEUP);
	input_set_abs_params(ts->input, ABS_MT_POSITION_X, 0, ts->max_x, 0, 0);
	input_set_abs_params(ts->input, ABS_MT_POSITION_Y, 0, ts->max_y, 0, 0);
	input_set_abs_params(ts->input, ABS_MT_TOUCH_MAJOR, 0, 255, 0, 0);
	input_set_abs_params(ts->input, ABS_MT_TOUCH_MINOR, 0, 255, 0, 0);
	input_set_abs_params(ts->input, ABS_MT_PRESSURE, 0, 255, 0, 0);

	ret = input_mt_init_slots(ts->input, MSS100_MAX_FINGERS,
				  INPUT_MT_DIRECT);
	if (ret)
		return ret;

	ret = input_register_device(ts->input);
	if (ret)
		return ret;

	mutex_init(&ts->lock);
	init_completion(&ts->resume_done);
	complete_all(&ts->resume_done);
	device_init_wakeup(dev, true);
	ts->enabled = true;
	ts->cmd_state = SEC_CMD_STATUS_WAITING;
	strscpy(ts->cmd_result, "NONE", sizeof(ts->cmd_result));

	if (client->irq > 0) {
		ret = devm_request_threaded_irq(dev, client->irq, NULL,
						mss100_irq_handler,
						IRQF_TRIGGER_LOW | IRQF_ONESHOT,
						dev_name(dev), ts);
		if (ret)
			return dev_err_probe(dev, ret,
					     "failed to request irq\n");
	}

	if (sysfs_create_file(&ts->input->dev.kobj, &dev_attr_enabled.attr))
		dev_warn(dev, "failed to create input enabled sysfs\n");

	ts->tsp_dev = sec_device_create(ts, "tsp");
	if (!IS_ERR(ts->tsp_dev)) {
		if (sysfs_create_group(&ts->tsp_dev->kobj, &mss100_sec_attr_group))
			dev_warn(dev, "failed to create tsp sysfs group\n");
		if (sysfs_create_link(&ts->tsp_dev->kobj, &ts->input->dev.kobj, "input"))
			dev_warn(dev, "failed to create tsp input symlink\n");
	} else {
		ts->tsp_dev = NULL;
	}

	dev_info(dev, "Melfas MSS100 (%s) max %ux%u fmt %u sz %u type %u\n",
		 name, ts->max_x, ts->max_y, ts->event_format, ts->event_size,
		 ts->event_size_type);

	return 0;
}

static int mss100_suspend(struct device *dev)
{
	struct mss100_ts *ts = dev_get_drvdata(dev);

	mutex_lock(&ts->lock);
	reinit_completion(&ts->resume_done);
	if (ts->lp_mode) {
		mss100_update_irq_wake(ts, true);
	} else if (ts->enabled) {
		if (ts->aot_enable && ts->client->irq > 0) {
			mss100_set_lp_mode(ts, true);
		} else if (ts->client->irq > 0) {
			disable_irq(ts->client->irq);
		}
	}
	mutex_unlock(&ts->lock);

	return 0;
}

static int mss100_resume(struct device *dev)
{
	struct mss100_ts *ts = dev_get_drvdata(dev);

	mutex_lock(&ts->lock);
	if (ts->enabled) {
		if (ts->lp_mode) {
			/* Read pending 0xF1 sponge DT2W packet before TO_TOUCH_MODE clears it */
			mss100_drain_lp_gesture(ts);
			mss100_set_lp_mode(ts, false);
		} else if (ts->client->irq > 0)
			enable_irq(ts->client->irq);
	}
	complete_all(&ts->resume_done);
	mutex_unlock(&ts->lock);

	return 0;
}

static DEFINE_SIMPLE_DEV_PM_OPS(mss100_pm_ops, mss100_suspend, mss100_resume);

static const struct of_device_id mss100_of_match[] = {
	{ .compatible = "melfas,mms_ts" },
	{ .compatible = "melfas,mss100" },
	{  }
};
MODULE_DEVICE_TABLE(of, mss100_of_match);

static const struct i2c_device_id mss100_i2c_id[] = {
	{ "melfas_mss100" },
	{  }
};
MODULE_DEVICE_TABLE(i2c, mss100_i2c_id);

static struct i2c_driver mss100_driver = {
	.driver = {
		.name = "melfas_mss100",
		.of_match_table = mss100_of_match,
		.pm = pm_sleep_ptr(&mss100_pm_ops),
	},
	.probe = mss100_probe,
	.id_table = mss100_i2c_id,
};
module_i2c_driver(mss100_driver);

MODULE_DESCRIPTION("Melfas MSS100 MIP4 I2C touchscreen driver");
MODULE_LICENSE("GPL");
