/* Run the normal controller callback, the merged input callback (if selected),
 * and the native two-front-wheel adapter. Impose the same slide in each build
 * so only the controller's response changes. */
static void check_flick_wheels_sweep(int slow_exit) {
    const float rad = 0.01745329252f, speed = slow_exit ? 24.0f : 22.0f;
    const int old_mouse = mouse_loaded;
    for (int use_merged = 0; use_merged <= 1; ++use_merged) {
        mouse_loaded = use_merged;
        for (int side = -1; side <= 1; side += 2) {
            putf(body-0x350,0); putf(body-0x348,speed);
            frames(60,0,0);
            const float start = (slow_exit ? 36.0f : 32.0f) * side;
            putf(body-0x350,speed*sinf(start*rad));
            putf(body-0x348,speed*cosf(start*rad));
            frames(60,.72f*side,.72f*side);
            int target_cross = -1, both_cross = -1;
            float furthest = 0, rebound = 0;
            for (int i=0; i<90; ++i) {
                const float slip = side * (slow_exit ? fmaxf(-20.0f,36.0f-i*.75f)
                                                    : fmaxf(-12.0f,32.0f-i*1.2f));
                const float stick = side * (slow_exit ? fmaxf(-1.0f,.80f-i*.30f)
                                                     : fmaxf(-1.0f,.72f-(i+1)*.34f));
                putf(body-0x350,speed*sinf(slip*rad));
                putf(body-0x348,speed*cosf(slip*rad));
                frames(1,stick,stick);
                if (target_cross<0 && side*manual_state.target<-.05f)
                    target_cross=i;
                if (both_cross<0 && side*wheels[0]<-.001f && side*wheels[1]<-.001f)
                    both_cross=i;
                if (both_cross>=0) {
                    float wheel=side*(wheels[0]+wheels[1])*.5f/rad;
                    furthest=fminf(furthest,wheel);
                    rebound=fmaxf(rebound,wheel-furthest);
                }
            }
            assert(target_cross >= 0 && both_cross >= target_cross);
            if (slow_exit)
                printf("Slow exit %d %+d rebound=%.4f deg\n",use_merged,side,rebound);
            else
                printf("Flick wheels %d %+d target=%d front=%d\n",use_merged,side,target_cross,both_cross);
        }
    }
    putf(body-0x350,0); putf(body-0x348,0);
    mouse_loaded = old_mouse;
    frames(60,0,0);
}
static void check_flick_wheels(void) {
    check_flick_wheels_sweep(0);
    check_flick_wheels_sweep(1);
}
