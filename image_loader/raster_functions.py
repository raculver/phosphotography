import numpy as np

def get_scan_boustrophedon(width, height, invert_y = False):
    '''These functions have been written deliberately verbosely with the intention of eventually mapping these over to c'''
    nSamps = height * width
    
    idx_lookup = [0]*nSamps # maps the flattened image indices to raster scan indices
    x_data = [0]*nSamps
    y_data = [0]*nSamps
    
    ctr = 0
    for i in range(height):
        if i%2 == 0:
            for j in range(width):
                iSamp = i*width + j
                x_data[ctr] = j
                y_data[ctr] = height - 1 - i if invert_y else i
                idx_lookup[iSamp] = ctr
                ctr += 1
        else:
            for j in range(width-1,-1,-1):
                iSamp = i*width + j
                x_data[ctr] = j
                y_data[ctr] = height - 1 - i if invert_y else i
                idx_lookup[iSamp] = ctr
                ctr += 1

    return idx_lookup, x_data, y_data

def get_scan_serpentine(width, height, invert_y = False):
    '''These functions have been written deliberately verbosely with the intention of eventually mapping these over to c'''
    nSamps = height * width
    
    idx_lookup = [0]*nSamps 
    x_data = [0]*nSamps
    y_data = [0]*nSamps
    
    ctr = 0
    for i in range(height):
        if (i%2 == 0):
            for j in range(1,width):
                iSamp = i*width + j
                x_data[ctr] = j
                y_data[ctr] = height - 1 - i if invert_y else i
                idx_lookup[iSamp] = ctr
                ctr += 1
        else:
            for j in range(width-1,0,-1):
                iSamp = i*width + j
                x_data[ctr] = j
                y_data[ctr] = height - 1 - i if invert_y else i
                idx_lookup[iSamp] = ctr
                ctr += 1
    
    for i in range(height-1,-1,-1):
        iSamp = i*width
        x_data[ctr] = 0
        y_data[ctr] = height - 1 - i if invert_y else i
        idx_lookup[iSamp] = ctr
        ctr += 1
    
    return idx_lookup, x_data, y_data

def apply_lookup(img, idx_lookup):
    flat = img.flatten()
    nSamps = len(idx_lookup)
    
    z_data = [0]*nSamps
    for i in range(nSamps):
        z_data[idx_lookup[i]] = flat[i]
        
    return z_data

def show_raster_plot(x_data, y_data, title = "", z_data = None, normalise = False, legend_loc = "lower left"):
    try:
        import matplotlib.pyplot as plt
        import matplotlib.colors as mcolors
    except:
        assert(False), "If you really want to use this, install matplotlib. I didn't want to add it to the dependencies."
    
    x = np.array(x_data, dtype = float)
    y = np.array(y_data, dtype = float)

    screen_color = (0.0,0.05,0.1,1)
    
    if normalise:
        x /= x.max()
        y /= y.max()
    
    f, axs = plt.subplots(1,2, figsize = (10,4))
    plt.suptitle(title)
    axs[0].plot(x, '.:')
    axs[0].plot(y,'.:')
    axs[0].grid()
    axs[0].set_xlabel("Samples")
    axs[0].set_ylabel("DAC Output")
    axs[0].legend(['x','y'], loc = legend_loc, framealpha = 1)
    axs[1].quiver(x[:-1], y[:-1],
               np.diff(x),np.diff(y),
               angles='xy',scale_units='xy',scale=1.1,
               color = (0.1,0.5,0.1))
    axs[1].set_xlabel("x pos")
    axs[1].set_ylabel("y pos")
    axs[1].axis("equal")
    axs[1].set_facecolor(screen_color)      

    if not (z_data is None):
        norm = mcolors.Normalize(vmin=min(z_data),vmax=max(z_data))
        cmap = plt.cm.gray
        colours = np.array(cmap(norm(z_data)))*[0, 1- screen_color[1],0,0] + np.array(screen_color) # convert to a green glow
        axs[1].scatter(x,y,color = np.array(colours), s = 20)

    plt.show()
    return f
    

if __name__ == "__main__":
    width, height = 16,16
    z_img = np.array([
        [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],
        [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],
        [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],
        [0,0,0,1,1,0,0,0,0,1,1,0,0,0,0,0],
        [0,0,0,1,1,1,0,0,0,1,1,1,0,0,0,0],
        [0,0,0,1,1,1,0,0,0,1,1,1,0,0,0,0],
        [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],
        [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],
        [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],
        [0,0,1,1,1,1,1,1,1,1,1,1,1,0,0,0],
        [0,0,1,1,1,0,0,0,0,0,1,1,1,0,0,0],
        [0,0,0,1,1,1,0,0,0,1,1,1,1,0,0,0],
        [0,0,0,0,1,1,1,1,1,1,1,1,0,0,0,0],
        [0,0,0,0,0,0,1,1,1,1,1,0,0,0,0,0],
        [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],
        [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],
    ])

    # Boustrophedon Scan
    idx_lookup1, x_data1, y_data1 = get_scan_boustrophedon(width, height, invert_y=True)
    z_data1 = apply_lookup(z_img, idx_lookup1)
    f1 = show_raster_plot(x_data1, y_data1, "Boustrophedon Scan for {} x {} pixels".format(width, height), z_data1, normalise=True)

    # Serpentine Scan
    idx_lookup2, x_data2, y_data2 = get_scan_serpentine(width, height, invert_y=True)
    z_data2 = apply_lookup(z_img, idx_lookup2)
    f2 = show_raster_plot(x_data2, y_data2, "Serpentine Scan for {} x {} pixels".format(width, height), z_data2, normalise=True)
