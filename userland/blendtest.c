/* Fill white, blend letter-like quads over it at once, compare on the GPU.
 * blendtest [secs [mode]]; mode bits: 1 clear instead of a filled quad,
 * 2 new atlas data each frame, 4 submit after each frame, 8 wait between fill and letters */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <gbm.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#define W 1024
#define DIE(...) do { printf(__VA_ARGS__); putchar('\n'); exit(1); } while (0)
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static GLuint sh(GLenum t,const char*s){GLuint h=glCreateShader(t);GLint ok;char l[999];glShaderSource(h,1,&s,0);glCompileShader(h);glGetShaderiv(h,GL_COMPILE_STATUS,&ok);if(!ok){glGetShaderInfoLog(h,999,0,l);DIE("shader: %s",l);}return h;}
static GLuint prog(const char*v,const char*f){GLuint p=glCreateProgram();GLint ok;glAttachShader(p,sh(GL_VERTEX_SHADER,v));glAttachShader(p,sh(GL_FRAGMENT_SHADER,f));glLinkProgram(p);glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok)DIE("link");return p;}
#define SIZE "ivec2 size(int i){return ivec2(24+(i*7+off.x)%17,28+(i*11+off.y)%21);}\nivec2 src(int i){return ivec2((i%16)*56+off.x%64,(i/16)*52+off.y%64);}\n"
static const char*full="#version 300 es\nuniform vec4 r;void main(){vec2 q=vec2(gl_VertexID&1,gl_VertexID>>1);gl_Position=vec4(mix(r.xy,r.zw,q)*2.-1.,0,1);}";
static const char*gv="#version 300 es\nprecision highp float;precision highp int;uniform ivec2 off;uniform int base;out vec2 tc;\n" SIZE
"void main(){int i=base+gl_InstanceID;vec2 q=vec2(gl_VertexID&1,gl_VertexID>>1)*vec2(size(i));tc=vec2(src(i))+q;gl_Position=vec4((vec2(ivec2(i%16,i/16)*64)+q)/512.-1.,0,1);}";
static const char*gf="#version 300 es\nprecision highp float;precision highp int;uniform sampler2D at;in vec2 tc;out vec4 o;void main(){o=vec4(0,0,0,1)*texelFetch(at,ivec2(tc),0).r;}";
static const char*cf="#version 300 es\nprecision highp float;precision highp int;uniform sampler2D at,fb;uniform ivec2 off;out vec4 o;\n" SIZE
"void main(){ivec2 p=ivec2(gl_FragCoord.xy),c=p&63;int i=(p.y>>6)*16+(p.x>>6);float e=1.;if(all(lessThan(c,size(i))))e=1.-texelFetch(at,src(i)+c,0).r;if(abs(texelFetch(fb,p,0).r-e)<.012)discard;o=vec4(e,0,0,1);}";
int main(int c,char**v){
	int secs=c>1?atoi(v[1]):5,mode=c>2?atoi(v[2]):0,fd=open("/dev/dri/renderD128",O_RDWR);
	if(fd<0){perror("open");return 1;}
	struct gbm_device*g=gbm_create_device(fd);if(!g)DIE("no gbm");
	EGLDisplay d=eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR,g,0);EGLint a,b;
	if(!eglInitialize(d,&a,&b))DIE("eglInitialize");eglBindAPI(EGL_OPENGL_ES_API);
	EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};EGLContext x=eglCreateContext(d,EGL_NO_CONFIG_KHR,0,ca);
	if(!x||!eglMakeCurrent(d,0,0,x))DIE("context");
	srandom(time(0)^getpid());GLuint t[3],f[2],q;unsigned char*m=malloc(W*W),*px=malloc(W*W*4);
	glPixelStorei(GL_UNPACK_ALIGNMENT,1);glGenTextures(3,t);glGenFramebuffers(2,f);glGenQueries(1,&q);
	for(int i=0;i<3;i++){glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,t[i]);glTexStorage2D(GL_TEXTURE_2D,1,i?GL_RGBA8:GL_R8,W,W);
		glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
		if(i){glBindFramebuffer(GL_FRAMEBUFFER,f[i-1]);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t[i],0);}}
	#define RND for(int i=0;i<W*W;i++){int r=random();m[i]=r&256?255:128+(r&127);}
	RND glActiveTexture(GL_TEXTURE0);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,W,W,GL_RED,GL_UNSIGNED_BYTE,m);
	GLuint pf=prog(full,"#version 300 es\nprecision highp float;out vec4 o;void main(){o=vec4(1);}"),pg=prog(gv,gf),pc=prog(full,cf);
	GLint fr=glGetUniformLocation(pf,"r"),go=glGetUniformLocation(pg,"off"),gb=glGetUniformLocation(pg,"base"),co=glGetUniformLocation(pc,"off");
	glUseProgram(pc);glUniform1i(glGetUniformLocation(pc,"fb"),1);glUniform4f(glGetUniformLocation(pc,"r"),0,0,1,1);
	glViewport(0,0,W,W);long n=0,bad=0,badpx=0,opaque=0;double s=now();
	while(now()-s<secs){for(int k=0;k<8;k++){int ox=random()&1023,oy=random()&1023;
		if(mode&2&&!k){int o=random()%977;glActiveTexture(GL_TEXTURE0);glPixelStorei(GL_UNPACK_ROW_LENGTH,W);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,W,W-1,GL_RED,GL_UNSIGNED_BYTE,m+o);}
		glBindFramebuffer(GL_FRAMEBUFFER,f[0]);
		for(int r=0;r<16;r++){glDisable(GL_BLEND);
			if(mode&1){glEnable(GL_SCISSOR_TEST);glScissor(0,r*64,W,64);glClearColor(1,1,1,1);glClear(GL_COLOR_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);}
			else{glUseProgram(pf);glUniform4f(fr,0,r/16.,1,(r+1)/16.);glDrawArrays(GL_TRIANGLE_STRIP,0,4);}
			if(mode&8)glFinish();
			glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);glUseProgram(pg);glUniform2i(go,ox,oy);glUniform1i(gb,r*16);glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,16);}
		if(mode&16&&n==256*1000){glEnable(GL_SCISSOR_TEST);glScissor(130,70,1,1);glClearColor(1,1,1,1);glClear(GL_COLOR_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);}	/* one wrong pixel: does the test see it? */
		glDisable(GL_BLEND);glBindFramebuffer(GL_FRAMEBUFFER,f[1]);glUseProgram(pc);glUniform2i(co,ox,oy);
		glBeginQuery(GL_ANY_SAMPLES_PASSED,q);glDrawArrays(GL_TRIANGLE_STRIP,0,4);glEndQuery(GL_ANY_SAMPLES_PASSED);
		GLuint any;glGetQueryObjectuiv(q,GL_QUERY_RESULT,&any);n+=256;
		if(any){bad++;if(bad<=6){glClearColor(1,1,0,0);glClear(GL_COLOR_BUFFER_BIT);glDrawArrays(GL_TRIANGLE_STRIP,0,4);
			unsigned char*z=malloc(W*W*4);glReadPixels(0,0,W,W,GL_RGBA,GL_UNSIGNED_BYTE,z);glBindFramebuffer(GL_FRAMEBUFFER,f[0]);glReadPixels(0,0,W,W,GL_RGBA,GL_UNSIGNED_BYTE,px);
			int sh=0;for(int i=0;i<W*W;i++)if(z[i*4+1]==0){badpx++;if(z[i*4]==0)opaque++;if(sh++<4)printf("  bad %ld: %d,%d (in letter %d,%d) want %02x got %02x\n",bad,i%W,i/W,i%W&63,i/W&63,z[i*4],px[i*4]);}
			printf("  bad %ld: %d pixels\n",bad,sh);free(z);}}
	}}
	printf("mode %d: %.1f M letters in %.0f s, bad frames %ld, first ones: %ld bad pixels, %ld solid, GL error %x\n",mode,n/1e6,now()-s,bad,badpx,opaque,glGetError());
	return bad!=0;}
