// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A walk of a paf widget tree, for the widgets of a class that no name finds. The walk only reads
 * the widgets; the launcher's thread walks explore_plugin's lists as well as paf's job.
 */

#ifndef CSU_WIDGET_TREE_H
#define CSU_WIDGET_TREE_H

/** Whether a widget is of a paf class or derives from it, by its virtual IsInherit. */
int widget_is(void *widget, const char *type);

/** How many children a widget has. */
int widget_child_count(const void *widget);

/**
 * The widgets of a class in a tree, depth first, within the walk's limits; a match's own children
 * are not searched.
 * @param root the tree's root, which may match itself
 * @param type the class name its WidgetType returns
 * @param found receives them
 * @param room found's places
 * @return how many were stored in found
 */
int widget_tree_find(void *root, const char *type, void **found, int room);

#endif
