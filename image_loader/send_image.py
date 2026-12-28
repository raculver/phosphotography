import cv2
import numpy as np
import serial
import struct
import numpy as np
from time import sleep
from raster_functions import get_scan_boustrophedon, get_scan_serpentine, apply_lookup, show_raster_plot

port_name = "COM6"

def image_to_raster_pattern(img_path, width = 240, height = 180, retrace=0, show = False, simulate = False, method = 'Serpentine', contrast_enhance = True):
    '''
    outshape specified as (height, width)
    '''
    meth = method.lower()[:4]
    assert (meth in ["serp", "bous"]), "Method must be serpentine or boustrophedon"
    # Load image
    img = cv2.imread(img_path)
    img = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
    
    # increase contrast
    #    gamma = 2.0
    #    img = np.clip(255.0 * (img/255.0) ** gamma, 0, 255).astype(np.uint8)
    if contrast_enhance:
        lo = np.percentile(img, 5)
        hi = np.percentile(img, 75)
        img = 255.0 * (img.astype(np.float32) - lo) / (hi-lo)
    img = np.clip(img, 0, 255).astype(np.uint8)
    
    # invert
    #img = np.clip(255-img, 0, 255).astype(np.uint8)
    

    # Resize
    img = cv2.resize(img, (width, height))
    return [],[],img.flatten()
    
    # Have a look at it
    if show: show_img(img)  

    # convert to raster pattern
    if meth == "serp":
        idx_lookup, x_data, y_data = get_scan_serpentine(width, height, invert_y=True) # invert y because y=0 is bottom of oscilloscope screen
    else:
        idx_lookup, x_data, y_data = get_scan_boustrophedon(width, height, invert_y=True) # invert y because y=0 is bottom of oscilloscope screen
    z_data = apply_lookup(img, idx_lookup)    
    
    if simulate:
        f1 = show_raster_plot(x_data, y_data, "Boustrophedon Scan for {} x {} pixels".format(width, height), z_data, normalise=False)

    # add retrace samples if you like
    retrace_samps = np.zeros(retrace)
    x_samps = np.hstack([x_data, retrace_samps]).astype(int)
    y_samps = np.hstack([y_data, retrace_samps]).astype(int)
    z_samps = np.hstack([z_data, retrace_samps]).astype(img.dtype)
    
    return x_samps, y_samps, z_samps

def show_img(img):
    cv2.imshow("", img)
    cv2.waitKey(0)
    cv2.destroyAllWindows()

def convert_8bit_to_3bit(z8):
    z3 = z8 // 32
    return z3
    
def convert_3bit_to_binary(z3_array):
    output = bytearray()
    bit_buffer = 0
    bits_used = 0
    
    for z3 in z3_array:
        bit_buffer |= z3 << bits_used           # put 3 bits in bit buffer
        bits_used += 3                          # keep count of bits used
        
        if (bits_used >= 8):                    # if we've reached a whole byte
            output.append(bit_buffer & 0xFF)    # AND the first 8 bits (255 in binary)
            bit_buffer >>= 8                    # wipe the byte we just stored
            bits_used -= 8                      # keep track of bits used
            
    if (bits_used > 0):                         # non-integer bytes occupied
        output.append(bit_buffer & 0xFF)        # load in the remaining values
        
    return output

def send_data(x,y,z, monitor = True):
    s = serial.Serial(port_name, 115200, timeout=1)
    #s.baudrate = 115200;
    data_loaded = False
    nSamps_bytes = struct.pack('<I', len(z))
    z_bytes = np.asarray(z, dtype=np.uint8).tobytes()
    x_bytes = np.asarray(x, dtype=np.uint8).tobytes()#np.asarray(x, dtype='<u2').tobytes()
    y_bytes = np.asarray(y, dtype=np.uint8).tobytes()#np.asarray(y, dtype='<u2').tobytes()
    
    msg=b""
    while((not data_loaded) or monitor):
        msg = s.readline()
        if len(msg)>0:
            print(msg)
        if "Give length" in str(msg):
            print(".. Giving length ..")
            s.write(nSamps_bytes) # send length as little endian
        if "Load data z" in str(msg):
            print(".. Sending z ..")
            s.write(z_bytes)
        if "Load data x" in str(msg):
            print(".. Sending x ..")
            s.write(x_bytes)
        if "Load data y" in str(msg):
            print(".. Sending y ..")
            s.write(y_bytes)
        if "Data loaded" in str(msg):
            data_loaded = True
        sleep(0.1)
    s.close()

if __name__ == "__main__":    
    img_path = "data/typhoon.jpg"
    width = 240
    height = 180
    retrace = 0  
    
    x,y,z = image_to_raster_pattern(img_path, width, height, retrace, show = False)
        
    send_data(x,y,z)

