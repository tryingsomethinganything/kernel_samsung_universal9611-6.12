/* SPDX-License-Identifier: GPL-2.0 */
#ifndef FIMC_IS_SCS_H
#define FIMC_IS_SCS_H

#ifdef CONFIG_SHADOW_CALL_STACK

#include <linux/types.h>

extern void fimc_scs_blob_call(void);

#define _FIMC_SCS_CALL0(fn) ({						\
	register unsigned long __fn asm("x16") = (unsigned long)(fn);	\
	register unsigned long __ret asm("x0");				\
	asm volatile("bl fimc_scs_blob_call"				\
		     : "=r"(__ret), "+r"(__fn)				\
		     :							\
		     : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8",	\
		       "x9", "x10", "x11", "x12", "x13", "x14", "x15",	\
		       "x17", "x30", "cc", "memory");			\
	__ret;								\
})

#define _FIMC_SCS_CALL1(fn, a0) ({					\
	register unsigned long __fn asm("x16") = (unsigned long)(fn);	\
	register unsigned long __a0 asm("x0") = (unsigned long)(a0);	\
	asm volatile("bl fimc_scs_blob_call"				\
		     : "+r"(__a0), "+r"(__fn)				\
		     :							\
		     : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8",	\
		       "x9", "x10", "x11", "x12", "x13", "x14", "x15",	\
		       "x17", "x30", "cc", "memory");			\
	__a0;								\
})

#define _FIMC_SCS_CALL2(fn, a0, a1) ({					\
	register unsigned long __fn asm("x16") = (unsigned long)(fn);	\
	register unsigned long __a0 asm("x0") = (unsigned long)(a0);	\
	register unsigned long __a1 asm("x1") = (unsigned long)(a1);	\
	asm volatile("bl fimc_scs_blob_call"				\
		     : "+r"(__a0), "+r"(__a1), "+r"(__fn)		\
		     :							\
		     : "x2", "x3", "x4", "x5", "x6", "x7", "x8",	\
		       "x9", "x10", "x11", "x12", "x13", "x14", "x15",	\
		       "x17", "x30", "cc", "memory");			\
	__a0;								\
})

#define _FIMC_SCS_CALL3(fn, a0, a1, a2) ({				\
	register unsigned long __fn asm("x16") = (unsigned long)(fn);	\
	register unsigned long __a0 asm("x0") = (unsigned long)(a0);	\
	register unsigned long __a1 asm("x1") = (unsigned long)(a1);	\
	register unsigned long __a2 asm("x2") = (unsigned long)(a2);	\
	asm volatile("bl fimc_scs_blob_call"				\
		     : "+r"(__a0), "+r"(__a1), "+r"(__a2), "+r"(__fn)	\
		     :							\
		     : "x3", "x4", "x5", "x6", "x7", "x8",		\
		       "x9", "x10", "x11", "x12", "x13", "x14", "x15",	\
		       "x17", "x30", "cc", "memory");			\
	__a0;								\
})

#define _FIMC_SCS_CALL4(fn, a0, a1, a2, a3) ({				\
	register unsigned long __fn asm("x16") = (unsigned long)(fn);	\
	register unsigned long __a0 asm("x0") = (unsigned long)(a0);	\
	register unsigned long __a1 asm("x1") = (unsigned long)(a1);	\
	register unsigned long __a2 asm("x2") = (unsigned long)(a2);	\
	register unsigned long __a3 asm("x3") = (unsigned long)(a3);	\
	asm volatile("bl fimc_scs_blob_call"				\
		     : "+r"(__a0), "+r"(__a1), "+r"(__a2), "+r"(__a3),	\
		       "+r"(__fn)					\
		     :							\
		     : "x4", "x5", "x6", "x7", "x8",			\
		       "x9", "x10", "x11", "x12", "x13", "x14", "x15",	\
		       "x17", "x30", "cc", "memory");			\
	__a0;								\
})

#define _FIMC_SCS_CALL5(fn, a0, a1, a2, a3, a4) ({			\
	register unsigned long __fn asm("x16") = (unsigned long)(fn);	\
	register unsigned long __a0 asm("x0") = (unsigned long)(a0);	\
	register unsigned long __a1 asm("x1") = (unsigned long)(a1);	\
	register unsigned long __a2 asm("x2") = (unsigned long)(a2);	\
	register unsigned long __a3 asm("x3") = (unsigned long)(a3);	\
	register unsigned long __a4 asm("x4") = (unsigned long)(a4);	\
	asm volatile("bl fimc_scs_blob_call"				\
		     : "+r"(__a0), "+r"(__a1), "+r"(__a2), "+r"(__a3),	\
		       "+r"(__a4), "+r"(__fn)				\
		     :							\
		     : "x5", "x6", "x7", "x8",				\
		       "x9", "x10", "x11", "x12", "x13", "x14", "x15",	\
		       "x17", "x30", "cc", "memory");			\
	__a0;								\
})

#define _FIMC_SCS_CALL6(fn, a0, a1, a2, a3, a4, a5) ({			\
	register unsigned long __fn asm("x16") = (unsigned long)(fn);	\
	register unsigned long __a0 asm("x0") = (unsigned long)(a0);	\
	register unsigned long __a1 asm("x1") = (unsigned long)(a1);	\
	register unsigned long __a2 asm("x2") = (unsigned long)(a2);	\
	register unsigned long __a3 asm("x3") = (unsigned long)(a3);	\
	register unsigned long __a4 asm("x4") = (unsigned long)(a4);	\
	register unsigned long __a5 asm("x5") = (unsigned long)(a5);	\
	asm volatile("bl fimc_scs_blob_call"				\
		     : "+r"(__a0), "+r"(__a1), "+r"(__a2), "+r"(__a3),	\
		       "+r"(__a4), "+r"(__a5), "+r"(__fn)		\
		     :							\
		     : "x6", "x7", "x8",				\
		       "x9", "x10", "x11", "x12", "x13", "x14", "x15",	\
		       "x17", "x30", "cc", "memory");			\
	__a0;								\
})

#define _FIMC_SCS_CALL7(fn, a0, a1, a2, a3, a4, a5, a6) ({		\
	register unsigned long __fn asm("x16") = (unsigned long)(fn);	\
	register unsigned long __a0 asm("x0") = (unsigned long)(a0);	\
	register unsigned long __a1 asm("x1") = (unsigned long)(a1);	\
	register unsigned long __a2 asm("x2") = (unsigned long)(a2);	\
	register unsigned long __a3 asm("x3") = (unsigned long)(a3);	\
	register unsigned long __a4 asm("x4") = (unsigned long)(a4);	\
	register unsigned long __a5 asm("x5") = (unsigned long)(a5);	\
	register unsigned long __a6 asm("x6") = (unsigned long)(a6);	\
	asm volatile("bl fimc_scs_blob_call"				\
		     : "+r"(__a0), "+r"(__a1), "+r"(__a2), "+r"(__a3),	\
		       "+r"(__a4), "+r"(__a5), "+r"(__a6), "+r"(__fn)	\
		     :							\
		     : "x7", "x8",					\
		       "x9", "x10", "x11", "x12", "x13", "x14", "x15",	\
		       "x17", "x30", "cc", "memory");			\
	__a0;								\
})

#define _FIMC_SCS_CALL8(fn, a0, a1, a2, a3, a4, a5, a6, a7) ({		\
	register unsigned long __fn asm("x16") = (unsigned long)(fn);	\
	register unsigned long __a0 asm("x0") = (unsigned long)(a0);	\
	register unsigned long __a1 asm("x1") = (unsigned long)(a1);	\
	register unsigned long __a2 asm("x2") = (unsigned long)(a2);	\
	register unsigned long __a3 asm("x3") = (unsigned long)(a3);	\
	register unsigned long __a4 asm("x4") = (unsigned long)(a4);	\
	register unsigned long __a5 asm("x5") = (unsigned long)(a5);	\
	register unsigned long __a6 asm("x6") = (unsigned long)(a6);	\
	register unsigned long __a7 asm("x7") = (unsigned long)(a7);	\
	asm volatile("bl fimc_scs_blob_call"				\
		     : "+r"(__a0), "+r"(__a1), "+r"(__a2), "+r"(__a3),	\
		       "+r"(__a4), "+r"(__a5), "+r"(__a6), "+r"(__a7),	\
		       "+r"(__fn)					\
		     :							\
		     : "x8",						\
		       "x9", "x10", "x11", "x12", "x13", "x14", "x15",	\
		       "x17", "x30", "cc", "memory");			\
	__a0;								\
})

#define _FIMC_SCS_GET_MACRO(_0, _1, _2, _3, _4, _5, _6, _7, _8, NAME, ...) NAME
#define FIMC_SCS_CALL(fn, ...)						\
	_FIMC_SCS_GET_MACRO(_0, ##__VA_ARGS__,				\
		_FIMC_SCS_CALL8, _FIMC_SCS_CALL7, _FIMC_SCS_CALL6,	\
		_FIMC_SCS_CALL5, _FIMC_SCS_CALL4, _FIMC_SCS_CALL3,	\
		_FIMC_SCS_CALL2, _FIMC_SCS_CALL1, _FIMC_SCS_CALL0)	\
		((fn), ##__VA_ARGS__)

#define FIMC_SCS_CB_DECL(fn)	extern void fimc_scs_cb_##fn(void)
#define FIMC_SCS_CB(fn)		((typeof(&(fn)))fimc_scs_cb_##fn)

FIMC_SCS_CB_DECL(fimc_is_log_write_console);
FIMC_SCS_CB_DECL(fimc_is_assert);
FIMC_SCS_CB_DECL(fimc_is_sema_init);
FIMC_SCS_CB_DECL(fimc_is_sema_finish);
FIMC_SCS_CB_DECL(fimc_is_sema_up);
FIMC_SCS_CB_DECL(fimc_is_sema_down);
FIMC_SCS_CB_DECL(fimc_is_mutex_init);
FIMC_SCS_CB_DECL(fimc_is_mutex_finish);
FIMC_SCS_CB_DECL(fimc_is_mutex_lock);
FIMC_SCS_CB_DECL(fimc_is_mutex_tryLock);
FIMC_SCS_CB_DECL(fimc_is_mutex_unlock);
FIMC_SCS_CB_DECL(fimc_is_timer_create);
FIMC_SCS_CB_DECL(fimc_is_timer_delete);
FIMC_SCS_CB_DECL(fimc_is_timer_reset);
FIMC_SCS_CB_DECL(fimc_is_timer_query);
FIMC_SCS_CB_DECL(fimc_is_timer_enable);
FIMC_SCS_CB_DECL(fimc_is_timer_disable);
FIMC_SCS_CB_DECL(fimc_is_register_interrupt);
FIMC_SCS_CB_DECL(fimc_is_unregister_interrupt);
FIMC_SCS_CB_DECL(fimc_is_enable_interrupt);
FIMC_SCS_CB_DECL(fimc_is_disable_interrupt);
FIMC_SCS_CB_DECL(fimc_is_clear_interrupt);
FIMC_SCS_CB_DECL(fimc_is_svc_spin_lock_save);
FIMC_SCS_CB_DECL(fimc_is_svc_spin_unlock_restore);
FIMC_SCS_CB_DECL(get_random_u32);
FIMC_SCS_CB_DECL(fimc_is_add_task);
FIMC_SCS_CB_DECL(fimc_is_get_usec);
FIMC_SCS_CB_DECL(fimc_is_log_write);
FIMC_SCS_CB_DECL(fimc_is_dva_dma_taaisp);
FIMC_SCS_CB_DECL(fimc_is_kva_dma_taaisp);
FIMC_SCS_CB_DECL(fimc_is_sleep);
FIMC_SCS_CB_DECL(fimc_is_inv_dma_taaisp);
FIMC_SCS_CB_DECL(fimc_is_alloc_dma_taaisp);
FIMC_SCS_CB_DECL(fimc_is_free_dma_taaisp);
FIMC_SCS_CB_DECL(fimc_is_spin_lock_init);
FIMC_SCS_CB_DECL(fimc_is_spin_lock_finish);
FIMC_SCS_CB_DECL(fimc_is_spin_lock);
FIMC_SCS_CB_DECL(fimc_is_spin_unlock);
FIMC_SCS_CB_DECL(fimc_is_spin_lock_irq);
FIMC_SCS_CB_DECL(fimc_is_spin_unlock_irq);
FIMC_SCS_CB_DECL(fimc_is_spin_lock_irqsave);
FIMC_SCS_CB_DECL(fimc_is_spin_unlock_irqrestore);
FIMC_SCS_CB_DECL(get_reg_addr);
FIMC_SCS_CB_DECL(fimc_is_lib_in_irq);
FIMC_SCS_CB_DECL(fimc_is_lib_flush_task_handler);
FIMC_SCS_CB_DECL(fimc_is_get_fd_data);
FIMC_SCS_CB_DECL(fimc_is_get_hybrid_fd_data);
FIMC_SCS_CB_DECL(fimc_is_dva_dma_tnr);
FIMC_SCS_CB_DECL(fimc_is_kva_dma_tnr);
FIMC_SCS_CB_DECL(fimc_is_inv_dma_tnr);
FIMC_SCS_CB_DECL(fimc_is_alloc_dma_tnr);
FIMC_SCS_CB_DECL(fimc_is_free_dma_tnr);
FIMC_SCS_CB_DECL(fimc_is_dva_dma_medrc);
FIMC_SCS_CB_DECL(fimc_is_kva_dma_medrc);
FIMC_SCS_CB_DECL(fimc_is_inv_dma_medrc);
FIMC_SCS_CB_DECL(fimc_is_alloc_dma_medrc);
FIMC_SCS_CB_DECL(fimc_is_free_dma_medrc);
FIMC_SCS_CB_DECL(fimc_is_get_binary_version);
FIMC_SCS_CB_DECL(fimc_is_event_write);
FIMC_SCS_CB_DECL(fimc_is_fwrite);
FIMC_SCS_CB_DECL(fimc_is_register_general_interrupt);
FIMC_SCS_CB_DECL(fimc_is_unregister_general_interrupt);
FIMC_SCS_CB_DECL(fimc_is_add_task_rta);
FIMC_SCS_CB_DECL(fimc_is_udelay);
FIMC_SCS_CB_DECL(fimc_is_usleep);
FIMC_SCS_CB_DECL(fimc_is_svc_spin_lock_save_rta);
FIMC_SCS_CB_DECL(fimc_is_svc_spin_unlock_restore_rta);
FIMC_SCS_CB_DECL(fimc_is_lib_vra_set_event_control);
FIMC_SCS_CB_DECL(fimc_is_lib_vra_set_event_fw_algs);
FIMC_SCS_CB_DECL(fimc_is_dva_vra);
FIMC_SCS_CB_DECL(fimc_is_inv_vra);
FIMC_SCS_CB_DECL(fimc_is_clean_vra);
FIMC_SCS_CB_DECL(fimc_is_lib_vra_assert);
FIMC_SCS_CB_DECL(fimc_is_lib_vra_callback_frw_abort);
FIMC_SCS_CB_DECL(fimc_is_lib_vra_callback_frw_hw_err);
FIMC_SCS_CB_DECL(fimc_is_lib_vra_callback_final_output_ready);
FIMC_SCS_CB_DECL(fimc_is_lib_vra_callback_crnt_fr_output_ready);
FIMC_SCS_CB_DECL(fimc_is_lib_vra_callback_end_input);
FIMC_SCS_CB_DECL(fimc_is_lib_vra_callback_frame_error);
FIMC_SCS_CB_DECL(fimc_is_lib_vra_callback_post_detect_ready);
FIMC_SCS_CB_DECL(fimc_is_lib_camera_callback);
FIMC_SCS_CB_DECL(fimc_is_lib_io_callback);

FIMC_SCS_CB_DECL(request_reset_interface);
FIMC_SCS_CB_DECL(get_calibrated_size);
FIMC_SCS_CB_DECL(get_bayer_order);
FIMC_SCS_CB_DECL(get_min_exposure_time);
FIMC_SCS_CB_DECL(get_max_exposure_time);
FIMC_SCS_CB_DECL(get_min_analog_gain);
FIMC_SCS_CB_DECL(get_max_analog_gain);
FIMC_SCS_CB_DECL(get_min_digital_gain);
FIMC_SCS_CB_DECL(get_max_digital_gain);
FIMC_SCS_CB_DECL(get_vsync_count);
FIMC_SCS_CB_DECL(get_vblank_count);
FIMC_SCS_CB_DECL(is_vvalid_period);
FIMC_SCS_CB_DECL(request_exposure);
FIMC_SCS_CB_DECL(adjust_exposure);
FIMC_SCS_CB_DECL(get_next_frame_timing);
FIMC_SCS_CB_DECL(get_frame_timing);
FIMC_SCS_CB_DECL(request_analog_gain);
FIMC_SCS_CB_DECL(request_gain);
FIMC_SCS_CB_DECL(adjust_analog_gain);
FIMC_SCS_CB_DECL(get_next_analog_gain);
FIMC_SCS_CB_DECL(get_analog_gain);
FIMC_SCS_CB_DECL(get_next_digital_gain);
FIMC_SCS_CB_DECL(get_digital_gain);
FIMC_SCS_CB_DECL(is_actuator_available);
FIMC_SCS_CB_DECL(is_flash_available);
FIMC_SCS_CB_DECL(is_companion_available);
FIMC_SCS_CB_DECL(is_ois_available);
FIMC_SCS_CB_DECL(is_aperture_available);
FIMC_SCS_CB_DECL(get_sensor_frame_timing);
FIMC_SCS_CB_DECL(get_sensor_cur_size);
FIMC_SCS_CB_DECL(get_sensor_max_fps);
FIMC_SCS_CB_DECL(get_sensor_cur_fps);
FIMC_SCS_CB_DECL(get_hdr_ratio_ctl_by_again);
FIMC_SCS_CB_DECL(get_sensor_use_dgain);
FIMC_SCS_CB_DECL(get_sensor_initial_aperture);
FIMC_SCS_CB_DECL(set_alg_reset_flag);
FIMC_SCS_CB_DECL(get_sensor_hdr_stat);
FIMC_SCS_CB_DECL(set_3a_alg_res_to_sens);
FIMC_SCS_CB_DECL(set_initial_exposure_of_setfile);
FIMC_SCS_CB_DECL(reserved0);
FIMC_SCS_CB_DECL(set_num_of_frame_per_one_3aa);
FIMC_SCS_CB_DECL(reserved1);
FIMC_SCS_CB_DECL(get_num_of_frame_per_one_3aa);
FIMC_SCS_CB_DECL(set_cur_uctl_list);
FIMC_SCS_CB_DECL(apply_sensor_setting);
FIMC_SCS_CB_DECL(request_reset_expo_gain);
FIMC_SCS_CB_DECL(set_sensor_info_mode_change);
FIMC_SCS_CB_DECL(update_sensor_dynamic_meta);
FIMC_SCS_CB_DECL(copy_sensor_ctl);
FIMC_SCS_CB_DECL(get_module_id);
FIMC_SCS_CB_DECL(get_module_position);
FIMC_SCS_CB_DECL(set_sensor_3a_mode);
FIMC_SCS_CB_DECL(get_initial_exposure_gain_of_sensor);
FIMC_SCS_CB_DECL(change_cis_mode);
FIMC_SCS_CB_DECL(start_of_frame);
FIMC_SCS_CB_DECL(end_of_frame);
FIMC_SCS_CB_DECL(apply_frame_settings);
FIMC_SCS_CB_DECL(request_flash);
FIMC_SCS_CB_DECL(request_flash_expo_gain);
FIMC_SCS_CB_DECL(update_flash_dynamic_meta);
FIMC_SCS_CB_DECL(set_aperture_value);
FIMC_SCS_CB_DECL(get_aperture_value);
FIMC_SCS_CB_DECL(set_paf_param);
FIMC_SCS_CB_DECL(get_paf_ready);
FIMC_SCS_CB_DECL(paf_reserved);
FIMC_SCS_CB_DECL(get_vc_dma_buf);
FIMC_SCS_CB_DECL(put_vc_dma_buf);
FIMC_SCS_CB_DECL(get_vc_dma_buf_info);
FIMC_SCS_CB_DECL(get_vc_dma_buf_max_size);
FIMC_SCS_CB_DECL(register_vc_dma_notifier);
FIMC_SCS_CB_DECL(unregister_vc_dma_notifier);
FIMC_SCS_CB_DECL(csi_reserved);
FIMC_SCS_CB_DECL(set_long_term_expo_mode);
FIMC_SCS_CB_DECL(set_low_noise_mode);
FIMC_SCS_CB_DECL(get_sensor_max_dynamic_fps);
FIMC_SCS_CB_DECL(get_static_mem);
FIMC_SCS_CB_DECL(get_delayed_preflash_time);
FIMC_SCS_CB_DECL(set_adjust_sync);
FIMC_SCS_CB_DECL(request_frame_length_line);
FIMC_SCS_CB_DECL(request_sensitivity);
FIMC_SCS_CB_DECL(get_sensor_flag);
FIMC_SCS_CB_DECL(set_sensor_stat_control_mode_change);
FIMC_SCS_CB_DECL(set_sensor_roi_control);
FIMC_SCS_CB_DECL(set_sensor_stat_control_per_frame);
FIMC_SCS_CB_DECL(set_sensor_lsc_table_init);
FIMC_SCS_CB_DECL(set_sensor_tone_control);
FIMC_SCS_CB_DECL(set_sensor_ev_control);
FIMC_SCS_CB_DECL(get_sensor_state);
FIMC_SCS_CB_DECL(get_reuse_3a_state);
FIMC_SCS_CB_DECL(set_reuse_ae_exposure);
FIMC_SCS_CB_DECL(dual_reserved_0);
FIMC_SCS_CB_DECL(dual_reserved_1);
FIMC_SCS_CB_DECL(request_wb_gain);
FIMC_SCS_CB_DECL(set_sensor_info_mfhdr_mode_change);

FIMC_SCS_CB_DECL(set_actuator_position_table);
FIMC_SCS_CB_DECL(set_soft_landing_config);
FIMC_SCS_CB_DECL(set_position);
FIMC_SCS_CB_DECL(get_cur_frame_position);
FIMC_SCS_CB_DECL(get_applied_actual_position);
FIMC_SCS_CB_DECL(get_prev_frame_position);
FIMC_SCS_CB_DECL(set_af_window_position);
FIMC_SCS_CB_DECL(get_status);

#else

#define FIMC_SCS_CALL(fn, ...)	((fn)(__VA_ARGS__))
#define FIMC_SCS_CB(fn)		(fn)

#endif /* CONFIG_SHADOW_CALL_STACK */

#endif /* FIMC_IS_SCS_H */
