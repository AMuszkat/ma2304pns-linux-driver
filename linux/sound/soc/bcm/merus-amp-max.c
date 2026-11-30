// SPDX-License-Identifier: GPL-2.0
/*
 * ASoC Driver for MERUS™ Amp piHAT Max
 *
 * Author:	Ariel Muszkat
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * version 2 as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 */

#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/kernel.h>
#include <linux/delay.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <sound/core.h>
#include <sound/pcm.h>
#include <sound/pcm_params.h>
#include <sound/soc.h>
#include <linux/i2c.h>
#include <linux/clk.h>

#include "../codecs/ma2304xx.h"

struct brd_drv_data {
	struct regmap *regmap;
	struct clk *sclk;
};


static struct gpio_desc *enable1_gpio;
static struct gpio_desc *enable2_gpio;
static struct gpio_desc *mute1_gpio;
static struct gpio_desc *mute2_gpio;
static struct gpio_desc *msel1_gpio;
static struct gpio_desc *msel2_gpio;
static struct gpio_desc *err1_gpio;
static struct gpio_desc *err2_gpio;
static struct gpio_desc *bst_en_gpio;

static bool pbtl_2ch = 0;
static bool btl_2ch = 1;
static bool btl_biamp_4ch = 0;
static bool btl_4ch = 0;
static bool	boost_on = 0;
static bool	boost_off = 0;

static int snd_rpi_merus_amp_max_get_gpios(struct platform_device *pdev)
{
	int ret = 0;
	
	// Get mute line for amp 1 and make sure it is muted
	mute1_gpio = devm_gpiod_get_optional(&pdev->dev, "mute1",
							    GPIOD_OUT_LOW);
			if (IS_ERR(mute1_gpio)) {
				ret = PTR_ERR(mute1_gpio);
				dev_err(&pdev->dev,
					"Failed to get mute 1 gpio: %d\n", ret);
				return ret;
				}
	// Get mute line for amp 2 and make sure it is muted
	mute2_gpio = devm_gpiod_get_optional(&pdev->dev, "mute2",
							    GPIOD_OUT_LOW);
			if (IS_ERR(mute2_gpio)) {
				ret = PTR_ERR(mute2_gpio);
				dev_err(&pdev->dev,
					"Failed to get mute 2 gpio: %d\n", ret);
				return ret;
				}
	// Get enable line for amp 1 and make sure it is disabled
	enable1_gpio = devm_gpiod_get_optional(&pdev->dev, "enable1",
							    GPIOD_OUT_LOW);
			if (IS_ERR(enable1_gpio)) {
				ret = PTR_ERR(enable1_gpio);
				dev_err(&pdev->dev,
					"Failed to get enable1 gpio: %d\n", ret);
				return ret;
				}
	// Get enable line for amp 2 and make sure it is disabled
	enable2_gpio = devm_gpiod_get_optional(&pdev->dev, "enable2",
							    GPIOD_OUT_LOW);
			if (IS_ERR(enable2_gpio)) {
				ret = PTR_ERR(enable2_gpio);
				dev_err(&pdev->dev,
					"Failed to get enable2 gpio: %d\n", ret);
				return ret;
				}
	// Get msel line for amp 1 and make sure it is disabled
	msel1_gpio = devm_gpiod_get_optional(&pdev->dev, "msel1",
								GPIOD_OUT_HIGH);
			if (IS_ERR(msel1_gpio)) {
				ret = PTR_ERR(msel1_gpio);
				dev_err(&pdev->dev,
					"Failed to get msel1 gpio: %d\n", ret);
				return ret;
				}
	// Get msel line for amp 2 and make sure it is disabled
	msel2_gpio = devm_gpiod_get_optional(&pdev->dev, "msel2",
							    GPIOD_OUT_HIGH);
			if (IS_ERR(msel2_gpio)) {
				ret = PTR_ERR(msel2_gpio);
				dev_err(&pdev->dev,
					"Failed to get msel2 gpio: %d\n", ret);
				return ret;
				}
	// Get error line for amp 1
	err1_gpio = devm_gpiod_get_optional(&pdev->dev, "err1",
								GPIOD_IN);
			if (IS_ERR(err1_gpio)) {
				ret = PTR_ERR(err1_gpio);
				dev_err(&pdev->dev,
					"Failed to get err1 gpio: %d\n", ret);
				return ret;
				}
	// Get error line for amp 2
	err2_gpio = devm_gpiod_get_optional(&pdev->dev, "err2",
							    GPIOD_IN);
			if (IS_ERR(err2_gpio)) {
				ret = PTR_ERR(err2_gpio);
				dev_err(&pdev->dev,
					"Failed to get err2 gpio: %d\n", ret);
				return ret;
				}
	// Get bst_en line for mp3428a and make sure it is disabled
	bst_en_gpio = devm_gpiod_get_optional(&pdev->dev, "bst_en",
								GPIOD_OUT_LOW);
			if (IS_ERR(bst_en_gpio)) {
				ret = PTR_ERR(bst_en_gpio);
				dev_err(&pdev->dev,
					"Failed to get bst_en gpio: %d\n", ret);
				return ret;
				}
	printk(KERN_ERR "amp_max_get_gpios");
	
	return ret;
}

static struct property amp2_enable_prop = {
	       .name = "status",
	       .length = 4 + 1, /* length 'okay' + 1 */
	       .value = "disabled",
	};

// Check if apart of init is neccesary to add hw_params
static int snd_rpi_merus_amp_max_init(struct snd_soc_pcm_runtime *rtd)
{
	//struct snd_soc_dai_link *dai = rtd->dai_link;
	//struct snd_soc_component *amp1 = asoc_rtd_to_codec(rtd, 0)->component;
	//struct snd_soc_component *amp2 = asoc_rtd_to_codec(rtd, 1)->component;
	//struct snd_soc_dai *cpu_dai = asoc_rtd_to_cpu(rtd, 0);
	struct device_node *amp2_node;
	struct property *amp2_prop;
	struct of_changeset ocs;
	int len;
	int ret;

	printk(KERN_INFO "start merus amp max init");

	if (pbtl_2ch)
	{
		gpiod_set_value_cansleep(msel1_gpio, 0);
		gpiod_set_value_cansleep(msel2_gpio, 0);
	}
	else if (btl_4ch || btl_biamp_4ch)
	{
		gpiod_set_value_cansleep(msel1_gpio, 1);
		gpiod_set_value_cansleep(msel2_gpio, 1);
	}
	else if (btl_2ch)
	{
		/* gpiod_set_value_cansleep(msel1_gpio, 1);
		
		amp2_node = of_find_node_by_name(amp2_node, "ma2304xx_21");
		amp2_prop = of_find_property(amp2_node, "status", &len);
		
		if (strcmp((char *)amp2_prop->value, "okey")) {
			//Disable unused amp2 using change_sets
			dev_info(rtd->dev, "disabling amplifier 2");
			of_changeset_init(&ocs);
			ret = of_changeset_update_property(&ocs, amp2_node,
							&amp2_enable_prop);
			if (ret) {
				dev_err(rtd->dev,
				"cannot disable amp2\n");
				return -ENODEV;
			}
			ret = of_changeset_apply(&ocs);
			if (ret) {
				dev_err(rtd->dev,
				"cannot disable amp2\n");
				return -ENODEV;
			}
		} 
		 */
	}
	else
	{
		dev_err(rtd->dev, "msel btl/pbtl properties not defined: \n");
	}
	
	msleep(1);
	//gpiod_set_value_cansleep(bst_en_gpio,1);
	msleep(5);
	gpiod_set_value_cansleep(enable1_gpio,1);
	//gpiod_set_value_cansleep(enable2_gpio,1);
	msleep(5);
	gpiod_set_value_cansleep(mute1_gpio,1);
	//gpiod_set_value_cansleep(mute2_gpio,1);

	// allow only fixed 32 clock counts per channel
	//snd_soc_dai_set_bclk_ratio(cpu_dai, 32*2);
	return 0;
}

static int snd_rpi_merus_amp_max_hw_params(
	struct snd_pcm_substream *substream, struct snd_pcm_hw_params *params)
{
	
	int ret = 0;
	
	struct snd_soc_pcm_runtime *rtd = substream->private_data;

	struct snd_soc_dai *amp1_dai = asoc_rtd_to_codec(rtd, 0);
	//struct snd_soc_dai *amp2_dai = asoc_rtd_to_codec(rtd, 1);
	struct snd_soc_dai *cpu_dai = asoc_rtd_to_cpu(rtd, 0);

	unsigned int width = snd_pcm_format_physical_width(
		params_format(params));
	
	ret = snd_soc_dai_set_bclk_ratio(cpu_dai, 2 * width);
	if (ret) {
		dev_err(rtd->dev, "set_bclk_ratio failed: %d\n", ret);
		return ret;
	}
	
	/* if(pbtl_2ch){
		ret = snd_soc_dai_set_tdm_slot(amp1_dai, 0x01, 0x01, 2, width);
		if (ret) {
			dev_err(rtd->dev, "set_tdm_slot failed: %d\n", ret);
			return ret;
		}
		ret = snd_soc_dai_set_tdm_slot(amp2_dai, 0x02, 0x02, 2, width);
		if (ret) {
			dev_err(rtd->dev, "set_tdm_slot failed: %d\n", ret);
			return ret;
		}		
	}
	else if(btl_biamp_4ch){
		ret = snd_soc_dai_set_tdm_slot(amp1_dai, 0x01, 0x01, 2, width);
		if (ret) {
			dev_err(rtd->dev, "set_tdm_slot failed: %d\n", ret);
			return ret;
		}
		//Only direct way to map slot 1 to ma2304xx ch1 apart from ch0
		snd_soc_component_write(amp1_dai->component, i2s_tdm_input_map1_a, 0x01);
		
		ret = snd_soc_dai_set_tdm_slot(amp2_dai, 0x02, 0x02, 2, width);
		if (ret) {
			dev_err(rtd->dev, "set_tdm_slot failed: %d\n", ret);
			return ret;
		}	
		//Only direct way to map slot 2 to ma2304xx ch1 apart from ch0
		snd_soc_component_write(amp2_dai->component, i2s_tdm_input_map1_a, 0x02);
	} */
	
	return ret;
}

/* machine stream operations */
static struct snd_soc_ops snd_rpi_merus_amp_max_ops = {
	.hw_params = snd_rpi_merus_amp_max_hw_params,
};

SND_SOC_DAILINK_DEFS(hifi,
	DAILINK_COMP_ARRAY(COMP_CPU("bcm2708-i2s.0")),
	DAILINK_COMP_ARRAY(COMP_CODEC("ma2304xx.1-0020", "ma2304xx-hifi")),
	DAILINK_COMP_ARRAY(COMP_PLATFORM("bcm2708-i2s.0")));


static struct snd_soc_dai_link snd_rpi_merus_amp_max_dai[] = {
{
	.name		= "MERUS™ Amp Max",
	.stream_name	= "MERUS™ Amp Max HiFi",
	.dai_fmt	= SND_SOC_DAIFMT_I2S | SND_SOC_DAIFMT_IB_IF |
				SND_SOC_DAIFMT_CBS_CFS,
	.ops		= &snd_rpi_merus_amp_max_ops,
	.init		= snd_rpi_merus_amp_max_init,
	SND_SOC_DAILINK_REG(hifi),
},
};

/* audio machine driver */
static struct snd_soc_card snd_rpi_merus_amp_max = {
	.name         = "snd_rpi_merus_amp_max",
	.driver_name  = "MerusAmpMax",
	.owner        = THIS_MODULE,
	.dai_link     = snd_rpi_merus_amp_max_dai,
	.num_links    = ARRAY_SIZE(snd_rpi_merus_amp_max_dai),
};

static int snd_rpi_merus_amp_max_probe(struct platform_device *pdev)
{
	int ret = 0;
	//struct device *dev = &pdev->dev;
	//struct device_node *dev_node = dev->of_node;

	snd_rpi_merus_amp_max.dev = &pdev->dev;

	if (pdev->dev.of_node) {
		struct device_node *i2s_node;
		struct snd_soc_dai_link *dai;

		dai = &snd_rpi_merus_amp_max_dai[0];
		i2s_node = of_parse_phandle(pdev->dev.of_node,
			"i2s-controller", 0);

		if (i2s_node) {
			dai->cpus->of_node = i2s_node;
			dai->platforms->of_node = i2s_node;
			dai->cpus->dai_name = NULL;
			dai->platforms->name = NULL;
		} else {
			return -EPROBE_DEFER;
			}

	}

	ret = snd_rpi_merus_amp_max_get_gpios(pdev);

	/* btl_2ch = of_property_read_bool(
		pdev->dev.of_node, "merus-amp-max,2ch-btl");
	pbtl_2ch = of_property_read_bool(
		pdev->dev.of_node, "merus-amp-max,2ch-pbtl");
	btl_biamp_4ch = of_property_read_bool(
		pdev->dev.of_node, "merus-amp-max,4ch-biamp-btl");
	btl_4ch = of_property_read_bool(
		pdev->dev.of_node, "merus-amp-max,4ch-btl");
	boost_on = of_property_read_bool(
		pdev->dev.of_node, "merus-amp-max,boost-on");
	boost_off = of_property_read_bool(
		pdev->dev.of_node, "merus-amp-max,boost-off"); */
			
	ret = devm_snd_soc_register_card(&pdev->dev,
			&snd_rpi_merus_amp_max);
	if (ret && ret != -EPROBE_DEFER) {
		dev_err(&pdev->dev,
			"snd_soc_register_card() failed: %d\n", ret);
		return ret;
	}
	if (ret == -EPROBE_DEFER)
		return ret;

	return ret;
}

static int snd_rpi_merus_amp_max_remove(struct platform_device *pdev)
{
	//if (IS_ERR(enable1_gpio))
		//return -EINVAL;

	/* toDo...*/
	
	return 0;
}

static const struct of_device_id snd_rpi_merus_amp_max_of_match[] = {
	{ .compatible = "merus,merus-amp-max", },
	{},
};

MODULE_DEVICE_TABLE(of, snd_rpi_merus_amp_max_of_match);

static struct platform_driver snd_rpi_merus_amp_max_driver = {
	.driver = {
		.name   = "snd-rpi-merus-amp-max",
		.owner  = THIS_MODULE,
		.of_match_table = snd_rpi_merus_amp_max_of_match,
	},
	.probe          = snd_rpi_merus_amp_max_probe,
	.remove		= snd_rpi_merus_amp_max_remove,
};

module_platform_driver(snd_rpi_merus_amp_max_driver);

MODULE_AUTHOR("Ariel Muszkat");
MODULE_DESCRIPTION("ASoC Driver for MERUS™ Amp piHAT Max");
MODULE_LICENSE("GPL v2");
