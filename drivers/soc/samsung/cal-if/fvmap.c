#include <linux/types.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/io.h>
#include <linux/debugfs.h>
#include <linux/uaccess.h>
#include <linux/kobject.h>
#include <soc/samsung/cal-if.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <soc/samsung/fvmap.h>

#include "cmucal.h"
#include "vclk.h"
#include "ra.h"

#define FVMAP_SIZE		(SZ_8K)
#define STEP_UV			(6250)

void __iomem *fvmap_base;
void __iomem *sram_fvmap_base;

static int init_margin_table[MAX_MARGIN_ID];
static int percent_margin_table[MAX_MARGIN_ID];

static int margin_mif;
static int margin_int;
static int margin_cpucl0;
static int margin_cpucl1;
static int margin_g3d;
static int margin_cam;
static int margin_disp;
static int margin_aud;
static int margin_cp;

static int volt_offset_percent;

module_param(margin_mif, int, 0);
module_param(margin_int, int, 0);
module_param(margin_cpucl0, int, 0);
module_param(margin_cpucl1, int, 0);
module_param(margin_g3d, int, 0);
module_param(margin_cam, int, 0);
module_param(margin_disp, int, 0);
module_param(margin_aud, int, 0);
module_param(margin_cp, int, 0);

module_param(volt_offset_percent, int, 0);

void margin_table_init(void)
{
	init_margin_table[MARGIN_MIF] = margin_mif;
	init_margin_table[MARGIN_INT] = margin_int;
	init_margin_table[MARGIN_CPUCL0] = margin_cpucl0;
	init_margin_table[MARGIN_CPUCL1] = margin_cpucl1;
	init_margin_table[MARGIN_G3D] = margin_g3d;
	init_margin_table[MARGIN_CAM] = margin_cam;
	init_margin_table[MARGIN_DISP] = margin_disp;
	init_margin_table[MARGIN_AUD] = margin_aud;
	init_margin_table[MARGIN_CP] = margin_cp;
}

int fvmap_set_raw_voltage_table(unsigned int id, int uV)
{
	struct fvmap_header *fvmap_header;
	struct rate_volt_header *fv_table;
	int num_of_lv;
	int idx, i;

	idx = GET_IDX(id);

	fvmap_header = sram_fvmap_base;
	fv_table = sram_fvmap_base + fvmap_header[idx].o_ratevolt;
	num_of_lv = fvmap_header[idx].num_of_lv;

	for (i = 0; i < num_of_lv; i++)
		fv_table->table[i].volt += uV;

	return 0;
}

static int get_vclk_id_from_margin_id(int margin_id)
{
	int size = cmucal_get_list_size(ACPM_VCLK_TYPE);
	int i;
	struct vclk *vclk;

	for (i = 0; i < size; i++) {
		vclk = cmucal_get_node(ACPM_VCLK_TYPE | i);

		if (vclk->margin_id == margin_id)
			return i;
	}

	return -EINVAL;
}

#define attr_percent(margin_id, type)								\
static ssize_t show_##type##_percent								\
(struct kobject *kobj, struct kobj_attribute *attr, char *buf)					\
{												\
	return snprintf(buf, PAGE_SIZE, "%d\n", percent_margin_table[margin_id]);		\
}												\
												\
static ssize_t store_##type##_percent								\
(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)		\
{												\
	int input, vclk_id;									\
												\
	if (!sscanf(buf, "%d", &input))								\
		return -EINVAL;									\
												\
	if (input < -100 || input > 100)							\
		return -EINVAL;									\
												\
	vclk_id = get_vclk_id_from_margin_id(margin_id);					\
	if (vclk_id == -EINVAL)									\
		return vclk_id;									\
	percent_margin_table[margin_id] = input;						\
	cal_dfs_set_volt_margin(vclk_id | ACPM_VCLK_TYPE, input);				\
												\
	return count;										\
}												\
												\
static struct kobj_attribute type##_percent =							\
__ATTR(type##_percent, 0600,									\
	show_##type##_percent, store_##type##_percent)

attr_percent(MARGIN_MIF, mif_margin);
attr_percent(MARGIN_INT, int_margin);
attr_percent(MARGIN_CPUCL0, cpucl0_margin);
attr_percent(MARGIN_CPUCL1, cpucl1_margin);
attr_percent(MARGIN_G3D, g3d_margin);
attr_percent(MARGIN_CAM, cam_margin);
attr_percent(MARGIN_DISP, disp_margin);
attr_percent(MARGIN_AUD, aud_margin);
attr_percent(MARGIN_CP, cp_margin);

/* State of the fvmap OC edits: -1 = not run, 0 = ok. */
static int fvmap_oc_state[3] = { -1, -1, -1 };

static ssize_t show_fvmap_oc(struct kobject *kobj, struct kobj_attribute *attr,
			     char *buf)
{
	return snprintf(buf, PAGE_SIZE, "cpucl0=%d cpucl1=%d g3d=%d\n",
			fvmap_oc_state[0], fvmap_oc_state[1], fvmap_oc_state[2]);
}

static struct kobj_attribute fvmap_oc_attr =
__ATTR(fvmap_oc, 0444, show_fvmap_oc, NULL);

static struct attribute *percent_margin_attrs[] = {
	&fvmap_oc_attr.attr,
	&mif_margin_percent.attr,
	&int_margin_percent.attr,
	&cpucl0_margin_percent.attr,
	&cpucl1_margin_percent.attr,
	&g3d_margin_percent.attr,
	&cam_margin_percent.attr,
	&disp_margin_percent.attr,
	&aud_margin_percent.attr,
	&cp_margin_percent.attr,
	NULL,
};

static const struct attribute_group percent_margin_group = {
	.attrs = percent_margin_attrs,
};

int fvmap_get_freq_volt_table(unsigned int id, void *freq_volt_table, unsigned int table_size)
{
	struct fvmap_header *fvmap_header = fvmap_base;
	struct rate_volt_header *fv_table;
	int idx, i, j;
	int num_of_lv;
	struct freq_volt *table = (struct freq_volt *)freq_volt_table;

	if (!IS_ACPM_VCLK(id))
		return -EINVAL;

	if (!table)
		return -ENOMEM;

	idx = GET_IDX(id);

	fvmap_header = fvmap_base;
	fv_table = fvmap_base + fvmap_header[idx].o_ratevolt;
	num_of_lv = fvmap_header[idx].num_of_lv;

	for (i = 0; i < table_size; i++) {
		for (j = 0; j < num_of_lv; j++) {
			if (fv_table->table[j].rate == table[i].rate)
				table[i].volt = fv_table->table[j].volt;
		}

		if (table[i].volt == 0) {
			if (table[i].rate > fv_table->table[0].rate)
				table[i].volt = fv_table->table[0].volt;
			else if (table[i].rate < fv_table->table[num_of_lv - 1].rate)
				table[i].volt = fv_table->table[num_of_lv - 1].volt;
		}
	}

	return 0;
}
EXPORT_SYMBOL_GPL(fvmap_get_freq_volt_table);

#if 0
int fvmap_get_raw_voltage_table(unsigned int id)
{
	struct fvmap_header *fvmap_header;
	struct rate_volt_header *fv_table;
	int idx, i;
	int num_of_lv;
	unsigned int table[20];

	idx = GET_IDX(id);

	fvmap_header = sram_fvmap_base;
	fv_table = sram_fvmap_base + fvmap_header[idx].o_ratevolt;
	num_of_lv = fvmap_header[idx].num_of_lv;

	for (i = 0; i < num_of_lv; i++)
		table[i] = fv_table->table[i].volt * STEP_UV;

	for (i = 0; i < num_of_lv; i++)
		printk("dvfs id : %d  %d Khz : %d uv\n", ACPM_VCLK_TYPE | id, fv_table->table[i].rate, table[i]);

	return 0;
}
#endif

int fvmap_get_voltage_table(unsigned int id, unsigned int *table)
{
	struct fvmap_header *fvmap_header = fvmap_base;
	struct rate_volt_header *fv_table;
	int idx, i;
	int num_of_lv;

	if (!IS_ACPM_VCLK(id))
		return 0;

	idx = GET_IDX(id);

	fvmap_header = fvmap_base;
	fv_table = fvmap_base + fvmap_header[idx].o_ratevolt;
	num_of_lv = fvmap_header[idx].num_of_lv;

	for (i = 0; i < num_of_lv; i++)
		table[i] = fv_table->table[i].volt;

	return num_of_lv;

}
EXPORT_SYMBOL_GPL(fvmap_get_voltage_table);

static void fvmap_copy_from_sram(void __iomem *map_base, void __iomem *sram_base)
{
	struct fvmap_header *fvmap_header, *header;
	struct rate_volt_header *old, *new;
	struct clocks *clks;
	struct pll_header *plls;
	struct vclk *vclk;
	unsigned int member_addr;
	unsigned int blk_idx;
	int size, margin;
	int i, j;
	void __iomem *header_base;

	fvmap_header = map_base;
	header = vmalloc(FVMAP_SIZE);
	memcpy(header, sram_base, FVMAP_SIZE);
	header_base = (void __iomem *)header;

	size = cmucal_get_list_size(ACPM_VCLK_TYPE);

	for (i = 0; i < size; i++) {
		/* load fvmap info */
		fvmap_header[i].dvfs_type = header[i].dvfs_type;
		fvmap_header[i].num_of_lv = header[i].num_of_lv;
		fvmap_header[i].num_of_members = header[i].num_of_members;
		fvmap_header[i].num_of_pll = header[i].num_of_pll;
		fvmap_header[i].num_of_mux = header[i].num_of_mux;
		fvmap_header[i].num_of_div = header[i].num_of_div;
		fvmap_header[i].gearratio = header[i].gearratio;
		fvmap_header[i].init_lv = header[i].init_lv;
		fvmap_header[i].num_of_gate = header[i].num_of_gate;
		fvmap_header[i].reserved[0] = header[i].reserved[0];
		fvmap_header[i].reserved[1] = header[i].reserved[1];
		fvmap_header[i].block_addr[0] = header[i].block_addr[0];
		fvmap_header[i].block_addr[1] = header[i].block_addr[1];
		fvmap_header[i].block_addr[2] = header[i].block_addr[2];
		fvmap_header[i].o_members = header[i].o_members;
		fvmap_header[i].o_ratevolt = header[i].o_ratevolt;
		fvmap_header[i].o_tables = header[i].o_tables;

		vclk = cmucal_get_node(ACPM_VCLK_TYPE | i);
		if (vclk == NULL)
			continue;
		pr_info("dvfs_type : %s - id : %x\n",
			vclk->name, fvmap_header[i].dvfs_type);
		pr_info("  num_of_lv      : %d\n", fvmap_header[i].num_of_lv);
		pr_info("  num_of_members : %d\n", fvmap_header[i].num_of_members);

		old = header_base + fvmap_header[i].o_ratevolt;
		new = map_base + fvmap_header[i].o_ratevolt;

		margin = init_margin_table[vclk->margin_id];
		if (margin)
			cal_dfs_set_volt_margin(i | ACPM_VCLK_TYPE, margin);

		if (volt_offset_percent) {
			if ((volt_offset_percent < 100) && (volt_offset_percent > -100)) {
				if (i < MAX_MARGIN_ID) {
					percent_margin_table[i] = volt_offset_percent;
					cal_dfs_set_volt_margin(i | ACPM_VCLK_TYPE, volt_offset_percent);
				}
			}
		}

		for (j = 0; j < fvmap_header[i].num_of_members; j++) {
			if (i == 8)	break;
			clks = header_base + fvmap_header[i].o_members;

			if (j < fvmap_header[i].num_of_pll) {
				plls = header_base + clks->addr[j];
				member_addr = plls->addr - 0x90000000;
			} else {

				member_addr = (clks->addr[j] & ~0x3) & 0xffff;
				blk_idx = clks->addr[j] & 0x3;


				member_addr |= ((fvmap_header[i].block_addr[blk_idx]) << 16) - 0x90000000;
			}


			vclk->list[j] = cmucal_get_id_by_addr(member_addr);

			if (vclk->list[j] == INVALID_CLK_ID)
				pr_info("  Invalid addr :0x%x\n", member_addr);
			else
				pr_info("  DVFS CMU addr:0x%x\n", member_addr);
		}

		for (j = 0; j < fvmap_header[i].num_of_lv; j++) {
			new->table[j].rate = old->table[j].rate;
			new->table[j].volt = old->table[j].volt;
			pr_info("  lv : [%7d], volt = %d uV (%d %%) \n",
				new->table[j].rate, new->table[j].volt,
				volt_offset_percent);
		}
	}

	vfree((void *)header);
}

/*
 * Real 2.3 GHz top step in the ACPM fvmap table.
 *
 * ACPM firmware owns CPUCL0/CPUCL1 DVFS and looks up each FREQ_REQ in
 * the rate/volt table in ACPM SRAM. The original CPUCL0/CPUCL1 tables
 * hold 19 levels and end at 130000 kHz, a level the kernel never
 * requests (the cpufreq list stops at 442000 kHz). To add 2300000 kHz
 * without moving any table, drop the 130000 kHz level and shift the 18
 * remaining levels down by one slot, all in place:
 *
 *   level 0: 2300000 kHz, 1250000 uV, PLL_CON3 0x02130600
 *            (M=531, P=6, S=0 -> 26 MHz * 531 / 6 = 2301 MHz)
 *   level 1: 2210000 kHz (was level 0), ...
 *   level 18: 182000 kHz (was level 17)
 *
 * Offsets, table sizes, num_of_lv (19) and PLL level stay unchanged.
 * Only level 0 in the original table was proven to work, so keep the
 * layout identical and change only the contents.
 */
#define FVMAP_OC_IDX_CPUCL0	2
#define FVMAP_OC_IDX_CPUCL1	3
#define FVMAP_OC_OLD_LV		19
#define FVMAP_OC_RATE		2300000
#define FVMAP_OC_VOLT		1250000
#define FVMAP_OC_PLL_CON3	0x02130600
#define FVMAP_OC_OLD_PLL	0x00ff0300
#define FVMAP_OC_OLD_LOW	130000

static void fvmap_oc_cpucl(void __iomem *sram, int idx, u32 expect_pll_addr)
{
	void __iomem *hdr = sram + idx * sizeof(struct fvmap_header);
	u16 o_members, o_ratevolt, o_tables, pll_off;
	u16 pll_level;
	u32 pll_addr, rate, pms, low_rate;
	int i;

	if (readb(hdr) != idx || readb(hdr + 1) != FVMAP_OC_OLD_LV) {
		pr_warn("fvmap oc: idx %d: unexpected header (type %d, num_of_lv %d)\n",
			idx, readb(hdr), readb(hdr + 1));
		fvmap_oc_state[idx - 2] = 1;
		return;
	}

	o_members = readw(hdr + 18);
	o_ratevolt = readw(hdr + 20);
	o_tables = readw(hdr + 22);
	pll_off = readw(sram + o_members);
	pll_addr = readl(sram + pll_off);
	pll_level = readw(sram + pll_off + 6);
	rate = readl(sram + o_ratevolt);
	pms = readl(sram + pll_off + 8);
	low_rate = readl(sram + o_ratevolt + (FVMAP_OC_OLD_LV - 1) * 8);

	if (pll_addr != expect_pll_addr || rate != 2210000 ||
	    pms != FVMAP_OC_OLD_PLL || pll_level != FVMAP_OC_OLD_LV) {
		pr_warn("fvmap oc: idx %d: unexpected table (rate %u, pll %#x, pms %#x, level %u)\n",
			idx, rate, pll_addr, pms, pll_level);
		fvmap_oc_state[idx - 2] = 2;
		return;
	}

	if (low_rate != FVMAP_OC_OLD_LOW) {
		pr_warn("fvmap oc: idx %d: unexpected lowest rate %u\n",
			idx, low_rate);
		fvmap_oc_state[idx - 2] = 3;
		return;
	}

	/* Shift levels 0..17 down by one slot, from high index to low. */
	for (i = FVMAP_OC_OLD_LV - 1; i >= 1; i--) {
		/* rate/volt (8 bytes per level) */
		writel(readl(sram + o_ratevolt + (i - 1) * 8),
		       sram + o_ratevolt + i * 8);
		writel(readl(sram + o_ratevolt + (i - 1) * 8 + 4),
		       sram + o_ratevolt + i * 8 + 4);
		/* PLL pms (4 bytes per level, after the 8-byte header) */
		writel(readl(sram + pll_off + 8 + (i - 1) * 4),
		       sram + pll_off + 8 + i * 4);
		/* tables: (level index, class) pair per level */
		writeb(i, sram + o_tables + i * 2);
		writeb(readb(sram + o_tables + (i - 1) * 2 + 1),
		       sram + o_tables + i * 2 + 1);
	}

	/* New top level. tables[0] keeps the old top class byte. */
	writel(FVMAP_OC_RATE, sram + o_ratevolt);
	writel(FVMAP_OC_VOLT, sram + o_ratevolt + 4);
	writel(FVMAP_OC_PLL_CON3, sram + pll_off + 8);
	writeb(0, sram + o_tables);

	fvmap_oc_state[idx - 2] = 0;
	pr_info("fvmap oc: idx %d: in-place top %d kHz, %d uV, PLL_CON3 %#x, dropped %d kHz\n",
		idx, FVMAP_OC_RATE, FVMAP_OC_VOLT, FVMAP_OC_PLL_CON3,
		FVMAP_OC_OLD_LOW);
}

/*
 * Small GPU top step in the ACPM fvmap table (G3D).
 *
 * The G3D table already holds 11 levels and tops out at 1196 MHz /
 * 893750 uV. The lowest level (100000 kHz) is not in the kernel GPU
 * DVFS table, so drop it, shift the 10 remaining levels down by one
 * slot and add a modest 1248 MHz level at the top:
 *
 *   26 MHz * 192 / 4 = 1248 MHz (M=192, P=4, S=0)
 *   925000 uV (1196 MHz + 31.25 mV)
 *
 * Offsets, table sizes, num_of_lv (11) and PLL level stay unchanged.
 * The edit is skipped when the table does not match the expected layout.
 */
#define FVMAP_OC_IDX_G3D	4
#define FVMAP_OC_G3D_OLD_LV	11
#define FVMAP_OC_G3D_RATE	1248000
#define FVMAP_OC_G3D_VOLT	925000
#define FVMAP_OC_G3D_PLL_CON3	0x00c00400
#define FVMAP_OC_G3D_OLD_RATE	1196000
#define FVMAP_OC_G3D_OLD_VOLT	893750
#define FVMAP_OC_G3D_OLD_LOW	100000

static void fvmap_oc_g3d(void __iomem *sram, int idx)
{
	void __iomem *hdr = sram + idx * sizeof(struct fvmap_header);
	u16 o_members, o_ratevolt, o_tables, pll_off;
	u16 pll_level;
	u32 pll_addr, rate, volt, low_rate;
	int i;

	if (readb(hdr) != idx || readb(hdr + 1) != FVMAP_OC_G3D_OLD_LV ||
	    readb(hdr + 2) != 1 || readb(hdr + 3) != 1) {
		pr_warn("fvmap oc: g3d: unexpected header (type %d, num_of_lv %d, members %d, pll %d)\n",
			readb(hdr), readb(hdr + 1), readb(hdr + 2), readb(hdr + 3));
		fvmap_oc_state[2] = 1;
		return;
	}

	o_members = readw(hdr + 18);
	o_ratevolt = readw(hdr + 20);
	o_tables = readw(hdr + 22);
	pll_off = readw(sram + o_members);
	pll_addr = readl(sram + pll_off);
	pll_level = readw(sram + pll_off + 6);
	rate = readl(sram + o_ratevolt);
	volt = readl(sram + o_ratevolt + 4);
	low_rate = readl(sram + o_ratevolt + (FVMAP_OC_G3D_OLD_LV - 1) * 8);

	if (rate != FVMAP_OC_G3D_OLD_RATE || volt != FVMAP_OC_G3D_OLD_VOLT ||
	    low_rate != FVMAP_OC_G3D_OLD_LOW || pll_level != FVMAP_OC_G3D_OLD_LV) {
		pr_warn("fvmap oc: g3d: unexpected table (rate %u, volt %u, low %u, pll %#x, level %u)\n",
			rate, volt, low_rate, pll_addr, pll_level);
		fvmap_oc_state[2] = 2;
		return;
	}

	/* One level index byte per level; must be 0..10. */
	for (i = 0; i < FVMAP_OC_G3D_OLD_LV; i++) {
		if (readb(sram + o_tables + i) != i) {
			pr_warn("fvmap oc: g3d: unexpected table entry %d at level %d\n",
				readb(sram + o_tables + i), i);
			fvmap_oc_state[2] = 3;
			return;
		}
	}

	/* Shift levels 0..9 down by one slot, from high index to low. */
	for (i = FVMAP_OC_G3D_OLD_LV - 1; i >= 1; i--) {
		writel(readl(sram + o_ratevolt + (i - 1) * 8),
		       sram + o_ratevolt + i * 8);
		writel(readl(sram + o_ratevolt + (i - 1) * 8 + 4),
		       sram + o_ratevolt + i * 8 + 4);
		writel(readl(sram + pll_off + 8 + (i - 1) * 4),
		       sram + pll_off + 8 + i * 4);
	}

	writel(FVMAP_OC_G3D_RATE, sram + o_ratevolt);
	writel(FVMAP_OC_G3D_VOLT, sram + o_ratevolt + 4);
	writel(FVMAP_OC_G3D_PLL_CON3, sram + pll_off + 8);

	fvmap_oc_state[2] = 0;
	pr_info("fvmap oc: g3d: in-place top %d kHz, %d uV, PLL_CON3 %#x, dropped %d kHz\n",
		FVMAP_OC_G3D_RATE, FVMAP_OC_G3D_VOLT, FVMAP_OC_G3D_PLL_CON3,
		FVMAP_OC_G3D_OLD_LOW);
}

int fvmap_init(void __iomem *sram_base)
{
	void __iomem *map_base;
	struct kobject *kobj;

	map_base = kzalloc(FVMAP_SIZE, GFP_KERNEL);

	fvmap_base = map_base;
	sram_fvmap_base = sram_base;
	pr_info("%s:fvmap initialize %p\n", __func__, sram_base);
	margin_table_init();
	fvmap_oc_cpucl(sram_base, FVMAP_OC_IDX_CPUCL0, 0xa090010c);
	fvmap_oc_cpucl(sram_base, FVMAP_OC_IDX_CPUCL1, 0xa080010c);
	fvmap_oc_g3d(sram_base, FVMAP_OC_IDX_G3D);
	fvmap_copy_from_sram(map_base, sram_base);

	/* percent margin for each doamin at runtime */
	kobj = kobject_create_and_add("percent_margin", kernel_kobj);
	if (!kobj)
		pr_err("Fail to create percent_margin kboject\n");

	if (sysfs_create_group(kobj, &percent_margin_group))
		pr_err("Fail to create percent_margin group\n");

	return 0;
}
EXPORT_SYMBOL_GPL(fvmap_init);

MODULE_LICENSE("GPL");
