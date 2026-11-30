#ifndef _MA2304XX_H_
#define _MA2304XX_H_
/*---------------------------data_alignment--------------------------------*/
// 00: I2S, 01: Left Justified, 10: Right Justified
#define data_alignment_a 0x0010
#define data_alignment_len 2
#define data_alignment_mask 0x03
#define data_alignment_shift 0x00
//---------------------------core_i2s_tdm_sck_pol------------------------*/
// 0: Data changes on rising edge of SCK, 1: Data changes on falling edge of SCK
#define i2s_tdm_sck_pol_a 0x0010
#define i2s_tdm_sck_pol_len 1
#define i2s_tdm_sck_pol_mask 0x10
#define i2s_tdm_sck_pol_shift 0x04
//---------------------------core_i2s_tdm_ws_fs_rising-------------------*/
// 0: Frame starts at falling FS, 1: Frame starts at rising FS
#define i2s_tdm_ws_fs_rising_a 0x0010
#define i2s_tdm_ws_fs_rising_len 1
#define i2s_tdm_ws_fs_rising_mask 0x80
#define i2s_tdm_ws_fs_rising_shift 0x07
//---------------------------core_i2s_tdm_slot_size---------------------*/
// Channel slot size: 00: 32bit, 01: 24bit, 10: 16bit
#define i2s_tdm_slot_size_a 0x0010
#define i2s_tdm_slot_size_len 2
#define i2s_tdm_slot_size_mask 0x60
#define i2s_tdm_slot_size_shift 0x05
//---------------------------core_i2s_tdm_data_size---------------------*/
// 00: 24bit, 01: 20bit, 10: 18bit, 11: 16bit
#define i2s_tdm_data_size_a 0x0010
#define i2s_tdm_data_size_len 2
#define i2s_tdm_data_size_mask 0x0c
#define i2s_tdm_data_size_shift 0x02
//---------------------------core_i2s_tdm_input_map0---------------*/
// Recieved slot number for Ch0 input [0 to 15]
#define i2s_tdm_input_map0_a 0x0012
#define i2s_tdm_input_map0_len 5
#define i2s_tdm_input_map0_mask 0x1f
#define i2s_tdm_input_map0_shift 0x00
//---------------------------core_i2s_tdm_input_map1---------------*/
// Recieved slot number for Ch1 input [0 to 15]
#define i2s_tdm_input_map1_a 0x0013
#define i2s_tdm_input_map1_len 5
#define i2s_tdm_input_map1_mask 0x1f
#define i2s_tdm_input_map1_shift 0x00
//---------------------------core_i2s_tdm_input_map2--------------*/
// Reserved
#define i2s_tdm_input_map2_a 0x0014
#define i2s_tdm_input_map2_len 5
#define i2s_tdm_input_map2_mask 0x1f
#define i2s_tdm_input_map2_shift 0x00
//---------------------------core_i2s_tdm_input_map3--------------*/
// Reserved
#define i2s_tdm_input_map3_a 0x0015
#define i2s_tdm_input_map3_len 5
#define i2s_tdm_input_map3_mask 0x1f
#define i2s_tdm_input_map3_shift 0x00
//---------------------------core_pa_standby--------------------------*/
// High to force chip standby.
#define pa_standby_a 0x0002
#define pa_standby_len 1
#define pa_standby_mask 0x10
#define pa_standby_shift 0x04
//-----------------------core__pa__volume_ch0-------------------------*/
// Channel 0 volume setting
#define volume_ch0_a 0x0003
#define volume_ch0_len 8
#define volume_ch0_mask 0xff
#define volume_ch0_shift 0x00
#define volume_ch0_reset 0x20
//----------------------core__pa__volume_ch1-------------------------*/
// Channel 1 volume setting
#define volume_ch1_a 0x0004
#define volume_ch1_len 8
#define volume_ch1_mask 0xff
#define volume_ch1_shift 0x00
#define volume_ch1_reset 0x20
#endif