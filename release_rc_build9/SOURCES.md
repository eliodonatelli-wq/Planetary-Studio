# Color Reference Lab
- Jupiter: approved `Giove-Cassini-stack.cube` from PIA04866, NASA/JPL/Space Science Institute, https://science.nasa.gov/resource/cassini-jupiter-portrait/
- Saturn: Cassini PIA06077, NASA/JPL/Space Science Institute, https://science.nasa.gov/resource/ringworld-waiting/
- Mars: Hubble true-color image, NASA/ESA/STScI, https://science.nasa.gov/asset/hubble/true-color-image-of-mars/

Jupiter applies the exact approved 3D LUT. Saturn and Mars use measured target chroma profiles, matched to the current stack by luminance rank, without matching clouds or changing the capture's structure. Custom accepts 3D .cube files or a planet photo on a dark background. At 0% or Off the original pipeline is used. At 200% the color difference is doubled before the output gamut clamp (not double global saturation).
