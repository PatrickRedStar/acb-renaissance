from PIL import Image, ImageDraw; import glob, os
C = {"CC_U_Ezio_Cloth_Top_2": (60,230), "CC_U_Ezio_Head": (400,560), "CON_All_Ground": (150,150), "CON_All_Brick": (120,200), "ACB_RMA": (20,30), "lgs_c04": (600,250)}
sh = Image.new("RGB", (6*330, 3*350), "black"); d = ImageDraw.Draw(sh); k = 0
for key, (x, y) in C.items():
    a = Image.open(glob.glob(f"ai_textures/samples/{key}*.png")[0]).convert("RGB"); b = Image.open(glob.glob(f"ai_textures/up4/{key}*.png")[0]).convert("RGB"); s = 160
    for j, im in enumerate((a.crop((x,y,x+s,y+s)).resize((640,640), Image.BICUBIC), b.crop((4*x,4*y,4*(x+s),4*(y+s))))):
        px, py = (k%3)*660 + j*330, (k//3)*350; sh.paste(im.resize((326,326), Image.LANCZOS) if False else im.crop((0,0,326,326)), (px, py+20)); d.text((px+3, py+4), f"{key} " + ("BEFORE" if j == 0 else "AI x4"), fill="white")
    k += 1
sh.crop((0,0,1980,700)).save("ai_textures/samples/_compare.png")
