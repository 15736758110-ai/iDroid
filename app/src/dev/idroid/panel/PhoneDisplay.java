// SPDX-License-Identifier: GPL-3.0-or-later
package dev.idroid.panel;

/** The phone's logical size and the pixels drawn per point, fixed for one boot. */
final class PhoneDisplay {
    static final String PREFS = "phone-display", WIDTH = "points", SCALE = "scale";
    static final int AUTO = -1;
    static final int[] WIDTHS = {320, 346, 390, 460, 520};
    final int points, quality, scale, width, height;

    PhoneDisplay(int requested, int quality) {
        this(requested, quality, false, true);
    }

    PhoneDisplay(int requested, int quality, boolean saving) {
        this(requested, quality, saving, true);
    }

    /** `gpu`: whether the GPU's host could draw for this boot (Gpu.hasHost). */
    PhoneDisplay(int requested, int quality, boolean saving, boolean gpu) {
        int valid = 390;
        for (int w : WIDTHS) if (w == requested) valid = w;
        points = valid;
        this.quality = quality == AUTO || quality == 2 ? quality : 3;
        // AUTO: two pixels a point where the guest is drawn on the CPU, or the phone saves power.
        // The software renderer's cost is the pixels it fills, and every picture crosses the panel
        // link and is uploaded again: measured on the OPPO A72 (PDYM20), 14.3 frames a second while
        // scrolling at 390@3 (1170x2532) and 16.9 at 390@2 (780x1688), with half the memory
        // traffic. Three is the user's own choice where it is chosen.
        scale = this.quality == AUTO ? (saving || !gpu ? 2 : 3) : this.quality;
        width = points * scale;
        // Round in points first so both backing scales have the same layout and even pixels.
        height = 2 * Math.round(points * 422f / 390f) * scale;
    }

    String spec() { return mode() + "@" + scale; }

    PhoneDisplay effective(java.util.List<String> args) {
        int i = args.lastIndexOf("--phone-display");
        if (i < 0 && quality == AUTO && args.contains("--panel")) return null;
        if (i < 0) return standard() ? null : this;
        if (i + 1 < args.size()) {
            for (int w : WIDTHS) for (int s = 2; s <= 3; s++) {
                PhoneDisplay candidate = new PhoneDisplay(w, s);
                if (candidate.spec().equals(args.get(i + 1))) return candidate;
            }
        }
        throw new IllegalArgumentException("Invalid --phone-display");
    }

    boolean standard() { return points == 390 && scale == 3; }
    String mode() { return width + "x" + height; }
}
