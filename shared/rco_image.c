// SPDX-License-Identifier: GPL-3.0-or-later
// An RCO file (firmware 4.82/4.88, all big-endian) and its GIM images, in the layout RCOMage
// reads and writes (PRFHeader of https://github.com/kakaroto/RCOMage/blob/master/src/rcofile.h).
// The unpacked tree's offsets count from the file's start, as if the header came before the tree,
// and an image pointer of 0 stands for no entry.
#include "rco_image.h"

#include <stddef.h>
#include <stdint.h>

#include "big_endian.h"
#include "dxt5.h"
#include "inflate.h"

#define HEADER_BYTES 0xa4
#define HEAD_BYTES 0xb0
#define HEADER_MAGIC 0x46525000u
#define WORD_COMPRESSION 3
#define WORD_LABELS 16
#define WORD_LABEL_BYTES 17
#define WORD_IMAGE_POINTERS 22
#define WORD_IMAGE_POINTER_BYTES 23
#define WORD_IMAGE_DATA 32
#define WORD_IMAGE_DATA_BYTES 33
#define WORD_TREE_PACKED 41
#define WORD_TREE_UNPACKED 42
#define COMPRESSION_ZLIB 1
#define COMPRESSION_SHIFT 4
#define ENTRY_TYPE_IMAGE 4
#define ENTRY_LABEL 4
#define ENTRY_HEADER_BYTES 0x28
#define IMAGE_FORMAT_GIM 5
#define IMAGE_COMPRESSION_ZLIB 1
#define IMAGE_PACKED 4
#define IMAGE_OFFSET 8
#define IMAGE_UNPACKED 0x10
#define IMAGE_BODY_BYTES 0x14
// More than the RCOs read need (4.88): the save plugin's tree unpacks to 46 KB, its images read
// to 84 KB; explore_category_game's tree to 84 KB, its folder to 56 KB, 219 KB decoded. Decoded
// DXT5 pixels are held to the images' limit too; as they are decoded the inflated GIM is held
// beside them, so a DXT5 image takes up to twice the images' limit at its peak, besides the tree
// and the images read before it.
#define TREE_MAX_BYTES 0x40000u
#define IMAGE_MAX_BYTES 0x80000u
#define GIM_HEAD_BYTES 0x10
#define BLOCK_HEAD_BYTES 0x10
#define BLOCK_SIZE 4
#define BLOCK_DATA 0xc
#define BLOCK_ROOT 2
#define BLOCK_PICTURE 3
#define BLOCK_IMAGE 4
#define GIM_FORMAT 4
#define GIM_ORDER 6
#define GIM_WIDTH 8
#define GIM_HEIGHT 0xa
#define GIM_BITS 0xc
#define GIM_ALIGNMENT 0xe
#define GIM_PIXELS_START 0x1c
#define GIM_PIXELS_END 0x20
#define GIM_HEADER_MIN 0x24
#define GIM_FORMAT_RGBA8888 3
#define GIM_FORMAT_DXT5 10
#define GIM_ORDER_ROWS 0
#define GIM_BITS_RGBA 32
#define GIM_BITS_DXT5 8
#define GIM_BYTES_PER_PIXEL 4
#define GIM_SIDE_MAX 4096u

static const uint8_t kGimMagic[GIM_HEAD_BYTES] = {'.', 'G', 'I', 'M', '1', '.', '0', '0',
                                                  0,   'P', 'S', 'P', 0,   0,   0,   0};

/** The file's header words, and its tree, inflated. */
typedef struct
{
    uint32_t words[HEAD_BYTES / 4];
    uint8_t *tree;
    uint32_t tree_bytes;
} rco_file;

/** A big-endian halfword. */
static uint32_t read_half(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 8) | bytes[1];
}

/** Whether bytes at an offset lie within a size. */
static int within(uint32_t offset, uint32_t bytes, uint32_t size)
{
    return offset <= size && bytes <= size - offset;
}

/** The tree's bytes at a file offset, when that many lie in the tree; NULL if not. */
static const uint8_t *tree_at(const rco_file *rco, uint32_t offset, uint32_t bytes)
{
    return offset >= HEADER_BYTES && within(offset - HEADER_BYTES, bytes, rco->tree_bytes)
               ? rco->tree + (offset - HEADER_BYTES)
               : NULL;
}

/** Reads a part of the file into a new block; NULL when it could not. */
static uint8_t *read_part(const rco_source *source, uint32_t offset, uint32_t bytes)
{
    uint8_t *part = (uint8_t *)source->allocate(bytes);
    if (part != NULL && !source->read(source->file, offset, part, bytes))
    {
        source->release(part);
        return NULL;
    }
    return part;
}

/** Inflates a zlib part of the file into a new block of its unpacked size; NULL if not. */
static uint8_t *inflate_part(const rco_source *source, uint32_t offset, uint32_t packed,
                             uint32_t unpacked, uint32_t max)
{
    if (packed == 0 || packed > max || unpacked == 0 || unpacked > max)
    {
        return NULL;
    }
    uint8_t *in = read_part(source, offset, packed);
    uint8_t *out = in != NULL ? (uint8_t *)source->allocate(unpacked) : NULL;
    size_t written = 0;
    const int inflated = out != NULL && zlib_inflate(in, packed, out, unpacked, &written);
    if (in != NULL)
    {
        source->release(in);
    }
    if (out != NULL && (!inflated || written != unpacked))
    {
        source->release(out);
        out = NULL;
    }
    return out;
}

/** Reads the header and inflates the tree; 0 when the file is no zlib-compressed RCO. */
static int open_file(const rco_source *source, rco_file *rco)
{
    uint8_t head[HEAD_BYTES];
    if (!source->read(source->file, 0, head, HEAD_BYTES))
    {
        return 0;
    }
    for (uint32_t i = 0; i < HEAD_BYTES / 4; ++i)
    {
        rco->words[i] = big_endian_word(head + i * 4);
    }
    if (rco->words[0] != HEADER_MAGIC ||
        rco->words[WORD_COMPRESSION] >> COMPRESSION_SHIFT != COMPRESSION_ZLIB)
    {
        return 0;
    }
    rco->tree_bytes = rco->words[WORD_TREE_UNPACKED];
    rco->tree = inflate_part(source, HEAD_BYTES, rco->words[WORD_TREE_PACKED], rco->tree_bytes,
                             TREE_MAX_BYTES);
    return rco->tree != NULL;
}

/** Whether a label of the labels' table is the name. */
static int label_is(const rco_file *rco, uint32_t label, const char *name)
{
    const uint32_t table = rco->words[WORD_LABELS];
    const uint32_t table_bytes = rco->words[WORD_LABEL_BYTES];
    for (uint32_t at = label;; ++at)
    {
        const uint8_t *byte = at < table_bytes ? tree_at(rco, table + at, 1) : NULL;
        if (byte == NULL || *byte != (uint8_t)*name)
        {
            return 0;
        }
        if (*name++ == '\0')
        {
            return 1;
        }
    }
}

/** The image entry of a label; NULL without one. */
static const uint8_t *find_entry(const rco_file *rco, const char *name)
{
    const uint32_t pointers = rco->words[WORD_IMAGE_POINTERS];
    const uint32_t bytes = rco->words[WORD_IMAGE_POINTER_BYTES];
    // Within the tree, so a broken count cannot run the search on for long.
    if (tree_at(rco, pointers, bytes) == NULL)
    {
        return NULL;
    }
    const uint32_t count = bytes / 4;
    for (uint32_t i = 0; i < count; ++i)
    {
        const uint8_t *pointer = tree_at(rco, pointers + i * 4, 4);
        const uint8_t *entry = pointer != NULL ? tree_at(rco, big_endian_word(pointer),
                                                         ENTRY_HEADER_BYTES + IMAGE_BODY_BYTES)
                                               : NULL;
        if (entry != NULL && entry[0] == ENTRY_TYPE_IMAGE &&
            label_is(rco, big_endian_word(entry + ENTRY_LABEL), name))
        {
            return entry;
        }
    }
    return NULL;
}

/**
 * A block of a GIM.
 * @param at where the block starts
 * @param parent_end where its parent block ends, which it must end within
 * @param id the id the block must have
 * @param data receives where the block's data starts
 * @param end receives where the block ends
 * @return 0 when it is not there as such
 */
static int gim_block(const uint8_t *gim, uint32_t at, uint32_t parent_end, uint32_t id,
                     uint32_t *data, uint32_t *end)
{
    if (!within(at, BLOCK_HEAD_BYTES, parent_end) || read_half(gim + at) != id)
    {
        return 0;
    }
    const uint32_t size = big_endian_word(gim + at + BLOCK_SIZE);
    const uint32_t offset = big_endian_word(gim + at + BLOCK_DATA);
    if (size < BLOCK_HEAD_BYTES || !within(at, size, parent_end) || offset < BLOCK_HEAD_BYTES ||
        offset > size)
    {
        return 0;
    }
    *data = at + offset;
    *end = at + size;
    return 1;
}

/**
 * The image block's header of a GIM.
 * @param header receives where the header starts
 * @param end receives where the image block ends
 * @return 0 when the GIM has none where it should be
 */
static int gim_image_header(const uint8_t *gim, uint32_t bytes, uint32_t *header, uint32_t *end)
{
    if (bytes < GIM_HEAD_BYTES)
    {
        return 0;
    }
    for (uint32_t i = 0; i < GIM_HEAD_BYTES; ++i)
    {
        if (gim[i] != kGimMagic[i])
        {
            return 0;
        }
    }
    uint32_t picture = 0;
    uint32_t root_end = 0;
    uint32_t image = 0;
    uint32_t picture_end = 0;
    return gim_block(gim, GIM_HEAD_BYTES, bytes, BLOCK_ROOT, &picture, &root_end) &&
           gim_block(gim, picture, root_end, BLOCK_PICTURE, &image, &picture_end) &&
           gim_block(gim, image, picture_end, BLOCK_IMAGE, header, end);
}

/**
 * Whether RGBA rows fit between the pixels' start and stop.
 * @param alignment the bytes a row's pitch is a multiple of; not 0
 * @param pitch receives the rows' pitch
 */
static int rgba_rows_fit(uint32_t width, uint32_t height, uint32_t alignment, uint32_t start,
                         uint32_t stop, uint32_t *pitch)
{
    const uint32_t row = width * GIM_BYTES_PER_PIXEL;
    *pitch = (row + alignment - 1) / alignment * alignment;
    return (stop - start) / *pitch >= height;
}

/**
 * Whether DXT5 blocks fit between the pixels' start and stop, and their decoded pixels in the
 * images' limit.
 */
static int dxt5_blocks_fit(uint32_t width, uint32_t height, uint32_t start, uint32_t stop)
{
    return width * height <= IMAGE_MAX_BYTES / GIM_BYTES_PER_PIXEL &&
           stop - start >= dxt5_bytes(width, height);
}

/**
 * Takes a GIM's pixels into the image: RGBA rows, or DXT5 blocks with no pitch.
 * @return the GIM's format, GIM_FORMAT_RGBA8888 or GIM_FORMAT_DXT5; 0 when it has no such pixels
 */
static uint32_t gim_pixels(const uint8_t *gim, uint32_t bytes, rco_image *image)
{
    uint32_t at = 0;
    uint32_t end = 0;
    if (!gim_image_header(gim, bytes, &at, &end) || !within(at, GIM_HEADER_MIN, end) ||
        read_half(gim + at) < GIM_HEADER_MIN || !within(at, read_half(gim + at), end))
    {
        return 0;
    }
    const uint8_t *header = gim + at;
    const uint32_t format = read_half(header + GIM_FORMAT);
    const uint32_t bits = read_half(header + GIM_BITS);
    const uint32_t width = read_half(header + GIM_WIDTH);
    const uint32_t height = read_half(header + GIM_HEIGHT);
    const uint32_t alignment = read_half(header + GIM_ALIGNMENT);
    const uint32_t start = big_endian_word(header + GIM_PIXELS_START);
    const uint32_t stop = big_endian_word(header + GIM_PIXELS_END);
    const int rgba = format == GIM_FORMAT_RGBA8888 && bits == GIM_BITS_RGBA;
    const int dxt5 = format == GIM_FORMAT_DXT5 && bits == GIM_BITS_DXT5;
    if (!(rgba || dxt5) || read_half(header + GIM_ORDER) != GIM_ORDER_ROWS || width == 0 ||
        width > GIM_SIDE_MAX || height == 0 || height > GIM_SIDE_MAX || alignment == 0 ||
        start > stop || !within(at, stop, end))
    {
        return 0;
    }
    uint32_t pitch = 0;
    if (rgba ? !rgba_rows_fit(width, height, alignment, start, stop, &pitch)
             : !dxt5_blocks_fit(width, height, start, stop))
    {
        return 0;
    }
    image->pixels = header + start;
    image->width = width;
    image->height = height;
    image->pitch = pitch;
    return format;
}

/** Decodes an image's DXT5 blocks into RGBA rows of a block of their own; 0 with no room. */
static int decode_dxt5(const rco_source *source, rco_image *image)
{
    uint8_t *rgba = source->allocate(image->width * image->height * GIM_BYTES_PER_PIXEL);
    if (rgba == NULL)
    {
        return 0;
    }
    dxt5_decode(image->pixels, image->width, image->height, rgba);
    image->block = rgba;
    image->pixels = rgba;
    image->pitch = image->width * GIM_BYTES_PER_PIXEL;
    return 1;
}

/** Reads the image of an entry; 0, and no block, when it is neither an RGBA nor a DXT5 GIM. */
static int read_image(const rco_source *source, const rco_file *rco, const uint8_t *entry,
                      rco_image *image)
{
    const uint8_t *body = entry + ENTRY_HEADER_BYTES;
    const uint32_t packed = big_endian_word(body + IMAGE_PACKED);
    const uint32_t offset = big_endian_word(body + IMAGE_OFFSET);
    const uint32_t unpacked = big_endian_word(body + IMAGE_UNPACKED);
    const uint32_t data_bytes = rco->words[WORD_IMAGE_DATA_BYTES];
    if (read_half(body) != IMAGE_FORMAT_GIM || read_half(body + 2) != IMAGE_COMPRESSION_ZLIB ||
        !within(offset, packed, data_bytes) ||
        rco->words[WORD_IMAGE_DATA] + offset < rco->words[WORD_IMAGE_DATA])
    {
        return 0;
    }
    uint8_t *gim = inflate_part(source, rco->words[WORD_IMAGE_DATA] + offset, packed, unpacked,
                                IMAGE_MAX_BYTES);
    if (gim == NULL)
    {
        return 0;
    }
    const uint32_t format = gim_pixels(gim, unpacked, image);
    if (format == GIM_FORMAT_RGBA8888)
    {
        image->block = gim;
        return 1;
    }
    // The decoded pixels are a block of their own; the GIM is no longer needed.
    const int decoded = format == GIM_FORMAT_DXT5 && decode_dxt5(source, image);
    source->release(gim);
    if (!decoded)
    {
        *image = (rco_image){0};
    }
    return decoded;
}

size_t rco_image_read(const rco_source *source, const char *const *labels, size_t count,
                      rco_image *images)
{
    for (size_t i = 0; i < count; ++i)
    {
        images[i] = (rco_image){0};
    }
    rco_file rco;
    if (!open_file(source, &rco))
    {
        return 0;
    }
    size_t read = 0;
    for (size_t i = 0; i < count; ++i)
    {
        const uint8_t *entry = find_entry(&rco, labels[i]);
        if (entry != NULL && read_image(source, &rco, entry, &images[i]))
        {
            ++read;
        }
    }
    source->release(rco.tree);
    return read;
}

void rco_image_free(const rco_source *source, rco_image *images, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        if (images[i].block != NULL)
        {
            source->release(images[i].block);
        }
        images[i] = (rco_image){0};
    }
}
