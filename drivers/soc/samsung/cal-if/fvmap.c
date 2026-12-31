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

static struct attribute *percent_margin_attrs[] = {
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
 * the rate/volt table in ACPM SRAM. The original CPUCL tables are
 * packed with 19 levels and have no free space to add a 20th one, so
 * the whole set of per-cluster tables is copied to free space at the
 * end of the fvmap area with one extra top level:
 *
 *   level 0: 2300000 kHz, 1250000 uV, PLL_CON3 0x02130600
 *            (M=531, P=6, S=0 -> 26 MHz * 531 / 6 = 2301 MHz)
 *   level 1..19: the original 19 levels, starting with
 *                2210000 kHz, 1225000 uV, PLL_CON3 0x00ff0300
 *
 * The old tables stay in place, unused. Header fields num_of_lv,
 * o_ratevolt and o_tables, and the PLL member offset, are updated to
 * point at the new copies.
 */
#define FVMAP_OC_IDX_CPUCL0	2
#define FVMAP_OC_IDX_CPUCL1	3
#define FVMAP_OC_OLD_LV		19
#define FVMAP_OC_NEW_LV		20
#define FVMAP_OC_RATE		2300000
#define FVMAP_OC_VOLT		1250000
#define FVMAP_OC_PLL_CON3	0x02130600
#define FVMAP_OC_OLD_PLL	0x00ff0300

/* New table area: CPUCL0 at 0x1000, CPUCL1 at 0x1200. Old data ends ~0x5a0. */
#define FVMAP_OC_BASE_CPUCL0	0x1000
#define FVMAP_OC_BASE_CPUCL1	0x1200
#define FVMAP_OC_TABLES_OFF	0x00	/* 20 levels * 2 bytes */
#define FVMAP_OC_RV_OFF		0x28	/* 20 levels * 8 bytes */
#define FVMAP_OC_PLL_OFF	0xc8	/* 8 byte header + 20 * 4 bytes pms */
#define FVMAP_OC_BLOCK_LEN	0x120

static int fvmap_oc_region_zero(void __iomem *sram, unsigned int off,
				unsigned int len)
{
	unsigned int i;

	for (i = 0; i < len; i++)
		if (readb(sram + off + i))
			return 0;

	return 1;
}

static void fvmap_oc_copy(void __iomem *sram, unsigned int dst,
			  unsigned int src, unsigned int len)
{
	unsigned int i;

	for (i = 0; i < len; i += 4)
		writel(readl(sram + src + i), sram + dst + i);
}

static void fvmap_oc_cpucl(void __iomem *sram, int idx, u32 expect_pll_addr,
			   unsigned int new_base)
{
	void __iomem *hdr = sram + idx * sizeof(struct fvmap_header);
	u16 o_members, o_ratevolt, o_tables, pll_off;
	u16 o_lock, pll_level;
	u32 pll_addr, rate, pms;
	unsigned int new_tables, new_rv, new_pll;
	int i;

	if (readb(hdr) != idx || readb(hdr + 1) != FVMAP_OC_OLD_LV) {
		pr_warn("fvmap oc: idx %d: unexpected header (type %d, num_of_lv %d)\n",
			idx, readb(hdr), readb(hdr + 1));
		return;
	}

	o_members = readw(hdr + 18);
	o_ratevolt = readw(hdr + 20);
	o_tables = readw(hdr + 22);
	pll_off = readw(sram + o_members);
	pll_addr = readl(sram + pll_off);
	o_lock = readw(sram + pll_off + 4);
	pll_level = readw(sram + pll_off + 6);
	rate = readl(sram + o_ratevolt);
	pms = readl(sram + pll_off + 8);

	if (pll_addr != expect_pll_addr || rate != 2210000 ||
	    pms != FVMAP_OC_OLD_PLL || pll_level != FVMAP_OC_OLD_LV) {
		pr_warn("fvmap oc: idx %d: unexpected table (rate %u, pll %#x, pms %#x, level %u)\n",
			idx, rate, pll_addr, pms, pll_level);
		return;
	}

	if (new_base + FVMAP_OC_BLOCK_LEN > FVMAP_SIZE ||
	    !fvmap_oc_region_zero(sram, new_base, FVMAP_OC_BLOCK_LEN)) {
		pr_warn("fvmap oc: idx %d: target area %#x is not free\n",
			idx, new_base);
		return;
	}

	new_tables = new_base + FVMAP_OC_TABLES_OFF;
	new_rv = new_base + FVMAP_OC_RV_OFF;
	new_pll = new_base + FVMAP_OC_PLL_OFF;

	/* tables: one (level index, class) pair per level, new top first */
	writeb(0, sram + new_tables);
	writeb(readb(sram + o_tables + 1), sram + new_tables + 1);
	for (i = 0; i < FVMAP_OC_OLD_LV; i++) {
		writeb(i + 1, sram + new_tables + (i + 1) * 2);
		writeb(readb(sram + o_tables + i * 2 + 1),
		       sram + new_tables + (i + 1) * 2 + 1);
	}

	/* rate/volt: new top level, then the 19 original levels */
	writel(FVMAP_OC_RATE, sram + new_rv);
	writel(FVMAP_OC_VOLT, sram + new_rv + 4);
	fvmap_oc_copy(sram, new_rv + 8, o_ratevolt, FVMAP_OC_OLD_LV * 8);

	/* PLL block: same address, 20 pms entries, new top pms first */
	writel(pll_addr, sram + new_pll);
	writew(o_lock, sram + new_pll + 4);
	writew(FVMAP_OC_NEW_LV, sram + new_pll + 6);
	writel(FVMAP_OC_PLL_CON3, sram + new_pll + 8);
	fvmap_oc_copy(sram, new_pll + 12, pll_off + 8, FVMAP_OC_OLD_LV * 4);

	/* switch the domain to the new copies */
	writew(new_pll, sram + o_members);
	writew(new_rv, hdr + 20);
	writew(new_tables, hdr + 22);
	writeb(FVMAP_OC_NEW_LV, hdr + 1);

	pr_info("fvmap oc: idx %d: %d levels, top %d kHz, %d uV, PLL_CON3 %#x, tables at %#x\n",
		idx, FVMAP_OC_NEW_LV, FVMAP_OC_RATE, FVMAP_OC_VOLT,
		FVMAP_OC_PLL_CON3, new_base);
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
	fvmap_oc_cpucl(sram_base, FVMAP_OC_IDX_CPUCL0, 0xa090010c,
			FVMAP_OC_BASE_CPUCL0);
	fvmap_oc_cpucl(sram_base, FVMAP_OC_IDX_CPUCL1, 0xa080010c,
			FVMAP_OC_BASE_CPUCL1);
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
