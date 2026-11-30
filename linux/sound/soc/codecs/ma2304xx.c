// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * MA230xx amplifier audio driver
 *
 * Author: Ariel Muszkat
 */

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of_device.h>
#include <linux/regmap.h>
#include <linux/regulator/consumer.h>
#include <linux/stddef.h>
#include <sound/pcm.h>
#include <sound/pcm_params.h>
#include <sound/soc.h>
#include <sound/tlv.h>
#include <asm/unaligned.h>
#include <linux/firmware.h>

#include "ma2304xx.h"

#define PROGRAM_MEM_ADDR 0x1000
#define PROGRAM_MEM_SIZE 2048
#define PROGRAM_PACK_SIZE 1278

/*Paste here the PROGRAM_CODE array exported
from the MERUS(TM) Amplifier Configurator.
The DSP program is not included in this repository: replace the
placeholder below with the Configurator's PROGRAM_CODE export
(PROGRAM_PACK_SIZE 16-bit words) before building. */
uint16_t PROGRAM_CODE [PROGRAM_PACK_SIZE] = { 0 };

uint8_t PROGRAM_CODE_DSP [PROGRAM_PACK_SIZE*2] = {
};

/* Currently the MERUS(TM) Amploifier Configurator exports program
data in 16bit. a pass data fucntion is neccesary to generate an
8bit program data array to write the dsp memory with a proper
bulk write*/
static int ma2304xx_pass_dsp_data(uint16_t* dsp_data_in, uint8_t* dsp_data_out)
{
	int i;

	for (i = 0; i < PROGRAM_PACK_SIZE*2; i++)
	{
		if (i % 2 == 0)
		{
			dsp_data_out[i] = (uint8_t)((dsp_data_in[(i)/2]) >> 8);
		}
		else
			dsp_data_out[i] = (uint8_t)(dsp_data_in[(i-1)/2]);	
	}

	return 0;
}

#define MA2304XX_MAX_SUPPLIES		3
#define MA2304XX_PCM_RATES (SNDRV_PCM_RATE_32000 | SNDRV_PCM_RATE_44100 |\
                            SNDRV_PCM_RATE_48000 | SNDRV_PCM_RATE_88200 |\
							SNDRV_PCM_RATE_96000 | SNDRV_PCM_RATE_176400|\
							SNDRV_PCM_RATE_192000)

#define MA2304XX_PCM_FORMATS (SNDRV_PCM_FMTBIT_S32_LE | SNDRV_PCM_FMTBIT_S24_LE |\
			   				  SNDRV_PCM_FMTBIT_S24_3LE | SNDRV_PCM_FMTBIT_S20_LE |\
							  SNDRV_PCM_FMTBIT_S20_3LE | SNDRV_PCM_FMTBIT_S16_LE)

struct ma2304xx_private {
	const struct ma2304xx_chip	*chip;
	struct regmap			*regmap;
	const char			*const *supply_names;
	int				num_supply_names;
	struct regulator_bulk_data	supplies[MA2304XX_MAX_SUPPLIES];
	struct clk			*mclk;
	unsigned int			format;
	struct gpio_desc		*enable_gpio;
	struct gpio_desc		*mute_gpio;
	struct gpio_desc *msel_gpio;
	struct gpio_desc *error_gpio;
	struct snd_soc_component_driver	component_driver;
	struct snd_soc_component *component;
};

//to do...
static int ma2304xx_get_gpios(struct ma2304xx_private *priv, struct device *dev)
{
	int ret = 0;
	
	// Get mute line and make sure it is muted
	priv->mute_gpio = devm_gpiod_get_optional(dev, "mute",
							    GPIOD_OUT_LOW);
			if (IS_ERR(priv->mute_gpio)) {
				ret = PTR_ERR(priv->mute_gpio);
				dev_err(dev,
					"Failed to get mute gpio: %d\n", ret);
				return ret;
				}
	// Get enable line and make sure it is disabled
	priv->enable_gpio = devm_gpiod_get_optional(dev, "enable",
							    GPIOD_OUT_LOW);
			if (IS_ERR(priv->enable_gpio)) {
				ret = PTR_ERR(priv->enable_gpio);
				dev_err(dev,
					"Failed to get enable gpio: %d\n", ret);
				return ret;
				}
	// Get msel line
	priv->msel_gpio = devm_gpiod_get_optional(dev, "msel",
								GPIOD_OUT_LOW);
			if (IS_ERR(priv->msel_gpio)) {
				ret = PTR_ERR(priv->msel_gpio);
				dev_err(dev,
					"Failed to get msel gpio: %d\n", ret);
				return ret;
				}
	// Get error line
	priv->error_gpio = devm_gpiod_get_optional(dev, "error",
								GPIOD_IN);
			if (IS_ERR(priv->error_gpio)) {
				ret = PTR_ERR(priv->error_gpio);
				dev_err(dev,
					"Failed to get error gpio: %d\n", ret);
				return ret;
				}
	
	return 0;
}

static int ma2304xx_set_dai_fmt(struct snd_soc_dai *dai, unsigned int format)
{
	unsigned int fmt;
	unsigned int sck_pol;
	unsigned int ws_pol;
	
	struct ma2304xx_private *priv = snd_soc_component_get_drvdata(dai->component);

	priv->format = format;

	/* set master/slave audio interface */
	switch (priv->format & SND_SOC_DAIFMT_MASTER_MASK) {
	case SND_SOC_DAIFMT_CBM_CFM:
		dev_err(dai->dev, "Unsupported master mode in codec: %u\n",
			priv->format & SND_SOC_DAIFMT_MASTER_MASK);
		return -EINVAL;
		break;
	case SND_SOC_DAIFMT_CBS_CFS:
		break;
	default:
		return -EINVAL;
	}

	/* interface format */
	switch (priv->format & SND_SOC_DAIFMT_FORMAT_MASK) {
	case SND_SOC_DAIFMT_I2S:
		fmt = 0x00;
		break;
	case SND_SOC_DAIFMT_RIGHT_J:
		fmt = 0x02;
		break;
	case SND_SOC_DAIFMT_LEFT_J:
		fmt = 0x01;
		break;
	case SND_SOC_DAIFMT_DSP_A:
		dev_err(dai->dev, "Unsupported dai format in codec: %u\n",
			priv->format & SND_SOC_DAIFMT_FORMAT_MASK);
		return -EINVAL;
		break;
	case SND_SOC_DAIFMT_DSP_B:
		dev_err(dai->dev, "Unsupported dai format in codec: %u\n",
			priv->format & SND_SOC_DAIFMT_FORMAT_MASK);
		return -EINVAL;
		break;
	default:
		return -EINVAL;
	}

	/* clock inversion */
	switch (priv->format & SND_SOC_DAIFMT_INV_MASK) {
	case SND_SOC_DAIFMT_NB_NF:
		sck_pol = 0x10;
		ws_pol = 0x00;
		break;
	case SND_SOC_DAIFMT_IB_IF:
		sck_pol = 0x00;
		ws_pol = 0x80;
		break;
	case SND_SOC_DAIFMT_IB_NF:
		sck_pol = 0x00;
		ws_pol = 0x00;
		break;
	case SND_SOC_DAIFMT_NB_IF:
		sck_pol = 0x10;
		ws_pol = 0x80;
		break;
	default:
		return -EINVAL;
	}

	/* set bits */
	regmap_update_bits(priv->regmap, data_alignment_a, data_alignment_mask, fmt);
	regmap_update_bits(priv->regmap, i2s_tdm_sck_pol_a, i2s_tdm_sck_pol_mask, sck_pol);
	regmap_update_bits(priv->regmap, i2s_tdm_ws_fs_rising_a, i2s_tdm_ws_fs_rising_mask, ws_pol);
	
	return 0;
}

static int ma2304xx_hw_params(struct snd_pcm_substream *substream,
			     struct snd_pcm_hw_params *params,
			     struct snd_soc_dai *dai)
{
	unsigned int slot_size;
	unsigned int data_size;
	int ret;	
	
	struct ma2304xx_private *priv = snd_soc_component_get_drvdata(dai->component);

    switch (params_format(params)) {
	case SNDRV_PCM_FORMAT_S16_LE:
		slot_size = 0x40;
		data_size = 0x0c;
		break;
	case SNDRV_PCM_FORMAT_S20_3LE:
		slot_size = 0x20;
		data_size = 0x04;
		break;
	case SNDRV_PCM_FORMAT_S20_LE:
		slot_size = 0x00;
		data_size = 0x04;
		break;
	case SNDRV_PCM_FORMAT_S24_3LE:
		slot_size = 0x20;
		data_size = 0x00;
		break;
	case SNDRV_PCM_FORMAT_S24_LE:
		slot_size = 0x00;
		data_size = 0x00;
		break;
	case SNDRV_PCM_FORMAT_S32_LE:
		slot_size = 0x00;
		data_size = 0x00;
		break;
	default:
		dev_err(dai->dev, "Unsupported word length: %u\n",
			params_format(params));
		return -EINVAL;
	}

	ret = regmap_update_bits(priv->regmap, i2s_tdm_slot_size_a,
				  i2s_tdm_slot_size_mask, slot_size);

	ret = regmap_update_bits(priv->regmap, i2s_tdm_data_size_a,
				  i2s_tdm_data_size_mask, data_size);

	return ret;
}

static int ma2304xx_set_dai_tdm_slot(struct snd_soc_dai *dai,
				    unsigned int tx_mask, unsigned int rx_mask,
				    int slots, int slot_width)
{
	u8 i = 0;

	unsigned int slot_count;
	
	unsigned int ma_tx_mask = tx_mask;
	unsigned int ma_tx_mask_c = tx_mask;

	u16 ma_slots_to_read[4]; // Slots int he TDM stream
								//mapped to DSP input channels
									//	0 to 3 respectively.

	u16 i2s_tdm_input_map_a[4] = {
		i2s_tdm_input_map0_a,
		i2s_tdm_input_map1_a,
		i2s_tdm_input_map2_a,
		i2s_tdm_input_map3_a };
	
	u16 i2s_tdm_input_map_mask[4] = {
		i2s_tdm_input_map0_mask,
		i2s_tdm_input_map1_mask,
		i2s_tdm_input_map2_mask,
		i2s_tdm_input_map3_mask };

	struct ma2304xx_private *priv = snd_soc_component_get_drvdata(dai->component);	
	
	//toDo: return err if mask size > ma ch number
	
	//Count tot number of active slots to read from as
	// it is not clear if @slots is this qty or not
	while (ma_tx_mask_c)
		{
			// clear the least significant bit set
			ma_tx_mask_c = ma_tx_mask_c & (ma_tx_mask_c - 1);
			slot_count++;
		}
	
	// From here clear ma_tx_mask and read next set bit to slotx.
	for (i = 0; i < slot_count; i++)
	{
		ma_slots_to_read[i] = __ffs(ma_tx_mask) - 1;
		ma_tx_mask &= ~ma_slots_to_read[i];
	}

	for (i = 0; i < slot_count; i++)
	{
		regmap_update_bits(priv->regmap, i2s_tdm_input_map_a[i],
				  	i2s_tdm_input_map_mask[i], ma_slots_to_read[i]); 
	}
	//toDo config for rx_mask
	return 0; 
}

static int ma2304xx_mute(struct snd_soc_dai *dai, int mute, int direction)
{
	int val = 0;
	
	struct snd_soc_component *component = dai->component;

	struct ma2304xx_private *priv;
	priv = snd_soc_component_get_drvdata(component);

	if (mute)
	{
		val = 0;
		regmap_update_bits(priv->regmap, pa_standby_a, pa_standby_mask, 0x10);
	}
	else
	{
		val = 1;
		regmap_update_bits(priv->regmap, pa_standby_a, pa_standby_mask, 0x00);
	}

	gpiod_set_value_cansleep(priv->mute_gpio, val);

	return 0;
}

static int ma2304xx_set_bias_level(struct snd_soc_component *component,
				  enum snd_soc_bias_level level)
{
	struct ma2304xx_private *priv = snd_soc_component_get_drvdata(component);

	//For now just use MA standby mode in SND_SOC_BIAS_OFF
	//Test later how it can be used in "PREPARE" transition

	printk(KERN_INFO "Entered set_bias_level");

	switch (level) {
	case SND_SOC_BIAS_ON:
		//regmap_update_bits(priv->regmap, pa_standby_a,
				  //pa_standby_mask, 0x00);
		break;
	case SND_SOC_BIAS_PREPARE:
		break;
	case SND_SOC_BIAS_STANDBY:
		//regmap_update_bits(priv->regmap, pa_standby_a,
				  //pa_standby_mask, 0x10);
		break;
	case SND_SOC_BIAS_OFF:
		break;
	}

	return 0;
}

static const struct snd_soc_dai_ops ma2304xx_dai_ops = {
	.set_fmt	= ma2304xx_set_dai_fmt,
	.hw_params	= ma2304xx_hw_params,
    .set_tdm_slot	= ma2304xx_set_dai_tdm_slot,
	.mute_stream	= ma2304xx_mute,
	.no_capture_mute = 1,
};

static const char *const ma2304xx_supply_names[] = {
	"VDD",
	"VDD_IO",
	"PVDD",
};

static const struct reg_default ma2304xx_reg_defaults[] = {
	{volume_ch0_a,	0x20},
	{volume_ch1_a,	0x20},
};

//Check with DSP and readable, defaults, voltatile, etc.
static const struct regmap_config ma2304xx_regmap_config = {
	.reg_bits			= 16,
	.val_bits			= 8,
	.max_register = 0x2fff,
	//.reg_defaults = ma2304xx_reg_defaults,
	//.num_reg_defaults = ARRAY_SIZE(ma2304xx_reg_defaults),
	.cache_type			= REGCACHE_RBTREE,
};

static const struct snd_soc_dapm_widget ma2304xx_dapm_widgets[] = {
	SND_SOC_DAPM_DAC("DACL", NULL, SND_SOC_NOPM, 0, 0),
	SND_SOC_DAPM_DAC("DACR", NULL, SND_SOC_NOPM, 0, 0),

	SND_SOC_DAPM_OUTPUT("OUT_0"),
	SND_SOC_DAPM_OUTPUT("OUT_1"),
};

static const struct snd_soc_dapm_route ma2304xx_dapm_routes[] = {
	{ "DACL",  NULL, "Playback" },
	{ "DACR",  NULL, "Playback" },

	{ "OUT_0", NULL, "DACL" },
	{ "OUT_1", NULL, "DACR" },
};

static int ma2304xx_component_probe(struct snd_soc_component *component)
{
	int ret;

	struct ma2304xx_private *priv = snd_soc_component_get_drvdata(component);

	ma2304xx_pass_dsp_data(PROGRAM_CODE, PROGRAM_CODE_DSP);
	
	ret = regmap_bulk_write(priv->regmap, 0x1000, PROGRAM_CODE_DSP, ARRAY_SIZE(PROGRAM_CODE_DSP));
	
	if (ret) {
		dev_err(component->dev, "Failed to write dsp: %d\n", ret);
		return ret;
	} 

	printk(KERN_ERR "load dsp");

	/* Other initialization ops for the amplfiier, change PMP mode, DSP settings, etc..*/
	
	return ret;
}

static const struct snd_soc_component_driver ma2304xx_component = {
	.probe				= ma2304xx_component_probe,
	.set_bias_level		= ma2304xx_set_bias_level,
	.dapm_widgets		= ma2304xx_dapm_widgets,
	.num_dapm_widgets	= ARRAY_SIZE(ma2304xx_dapm_widgets),
	.dapm_routes		= ma2304xx_dapm_routes,
	.num_dapm_routes	= ARRAY_SIZE(ma2304xx_dapm_routes),
	.use_pmdown_time	= 1,
	.endianness		= 1,
	.non_legacy_dai_naming	= 1,
};

static struct snd_soc_dai_driver ma2304xx_dai = {
	.name = "ma2304xx-hifi",
	.playback = {
		.stream_name = "Playback",
		.channels_min = 2,
		.channels_max = 2,
		.rates = MA2304XX_PCM_RATES,
		.formats = MA2304XX_PCM_FORMATS,
	},
	.capture = {
		.stream_name = "Capture",
		.channels_min = 2,
		.channels_max = 16,
		.rates = MA2304XX_PCM_RATES,
		.formats = MA2304XX_PCM_FORMATS,
	},
	.ops = &ma2304xx_dai_ops,
};

static const struct of_device_id ma2304xx_of_match[];

static int ma2304xx_i2c_probe(struct i2c_client *client,
			     const struct i2c_device_id *id)
{
	struct ma2304xx_private *priv;
	struct device *dev = &client->dev;
	int i, ret;
	const struct firmware *fw;

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;
	i2c_set_clientdata(client, priv);

	/* ret = request_firmware(&fw, "dsp.hex", dev);
	if (ret) {
		dev_err(dev, "Failed to requets firmware: %d\n", ret);
		return ret;	
	} */

	if (WARN_ON(priv->num_supply_names > MA2304XX_MAX_SUPPLIES))
		return -EINVAL;
	for (i = 0; i < priv->num_supply_names; i++)
		priv->supplies[i].supply = priv->supply_names[i];

	ret = devm_regulator_bulk_get(dev, priv->num_supply_names,
				      priv->supplies);
	if (ret) {
		dev_err(dev, "Failed to get supplies: %d\n", ret);
		return ret;
	}
	ret = regulator_bulk_enable(priv->num_supply_names,
				    priv->supplies);
	if (ret) {
		dev_err(dev, "Failed to enable supplies: %d\n", ret);
		return ret;
	}

	ret = ma2304xx_get_gpios(priv, dev);

	msleep(2);
	gpiod_set_value_cansleep(priv->enable_gpio, 1);

	priv->regmap = devm_regmap_init_i2c(client,
					&ma2304xx_regmap_config);
	if (IS_ERR(priv->regmap)) {
		ret = PTR_ERR(priv->regmap);
		goto disable_regs;
	}

	//release_firmware(fw);

	//memcpy(&priv->component_driver, &ma2304xx_component, sizeof(priv->component_driver));

	ret = devm_snd_soc_register_component(dev,
				      &ma2304xx_component,
				      &ma2304xx_dai, 1);
	if (ret)
		goto disable_regs;

	return ret;

disable_regs:
	regulator_bulk_disable(priv->num_supply_names, priv->supplies);
	printk(KERN_INFO "In disable_regs");
	return ret;
}

static int ma2304xx_i2c_remove(struct i2c_client *client)
{
	struct ma2304xx_private *priv = i2c_get_clientdata(client);

	regulator_bulk_disable(priv->num_supply_names, priv->supplies);

	return 0;
}

static const struct of_device_id ma2304xx_of_match[] = {
	{ .compatible = "ma,ma2304xx", },
	{ }
};
MODULE_DEVICE_TABLE(of, ma2304xx_of_match);

static const struct i2c_device_id ma2304xx_i2c_id[] = {
	{ "ma2304xx", 0},
	{ }
};
MODULE_DEVICE_TABLE(i2c, ma2304xx_i2c_id);

static struct i2c_driver ma2304xx_i2c_driver = {
	.driver = {
		.name = "ma2304xx",
		.of_match_table = of_match_ptr(ma2304xx_of_match),
	},
	.probe = ma2304xx_i2c_probe,
	.remove = ma2304xx_i2c_remove,
	.id_table = ma2304xx_i2c_id,
};
module_i2c_driver(ma2304xx_i2c_driver);

MODULE_DESCRIPTION("ASoC MA23xx driver");
MODULE_AUTHOR("Ariel Muszkat");
MODULE_LICENSE("GPL");
