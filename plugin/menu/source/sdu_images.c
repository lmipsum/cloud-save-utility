// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * ps3_savedata_plugin (4.82/4.88, ELF addresses) takes its overwrite question's arrow,
 * tex_backup_arrow, and the PS3's icon of its media table (0x7ae40), item_tex_ps3_icon, from its
 * own view (0x3cfb4, 0x3dc90). That view is loaded only while the utility runs, so the images are
 * read from its RCO here.
 * The file is only opened for reading; its parts are inflated on the VSH's heap and freed once
 * the surfaces have their copy.
 */
#include "sdu_images.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "image_surface.h"
#include "csu_log.h"
#include "rco_image.h"
#include "vsh_types.h"

#define SDU_RCO "/dev_flash/vsh/resource/ps3_savedata_plugin.rco"

/** The images' labels in the RCO, in enum sdu_image's order. */
static const char *const kLabels[SDU_IMAGE_COUNT] = {"tex_backup_arrow", "item_tex_ps3_icon"};

/** Reads bytes of the open file at an offset. */
static int read_file(void *file, uint32_t offset, void *buffer, uint32_t bytes)
{
    uint64_t read = 0;
    return cellFsReadWithOffset(*(const int *)file, offset, buffer, bytes, &read) == 0 &&
           read == bytes;
}

/** The reader's blocks: on the VSH's heap. */
static void *allocate(uint32_t bytes)
{
    return vsh_new(bytes);
}

/** Frees a block of allocate's. */
static void release(void *block)
{
    vsh_delete(block);
}

void sdu_images_load(void *pool, void *surfaces[SDU_IMAGE_COUNT])
{
    for (int i = 0; i < SDU_IMAGE_COUNT; ++i)
    {
        surfaces[i] = NULL;
    }
    int file = -1;
    if (cellFsOpen(SDU_RCO, CELL_FS_O_RDONLY, &file, NULL, 0) != 0)
    {
        csu_log("SDU RCO not opened");
        return;
    }
    const rco_source source = {read_file, allocate, release, &file};
    rco_image images[SDU_IMAGE_COUNT];
    rco_image_read(&source, kLabels, SDU_IMAGE_COUNT, images);
    cellFsClose(file);
    for (int i = 0; i < SDU_IMAGE_COUNT; ++i)
    {
        if (images[i].block != NULL)
        {
            surfaces[i] =
                image_surface_from_rgba(images[i].pixels, (int)images[i].width,
                                        (int)images[i].height, (int)images[i].pitch, pool);
        }
    }
    rco_image_free(&source, images, SDU_IMAGE_COUNT);
}
