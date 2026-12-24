/* Off-screen OpenGL ES test: draw with the GPU, read back, compare. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <time.h>
#include <gbm.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#define N 512
#define DIE(...) do { printf(__VA_ARGS__); putchar('\n'); exit(1); } while (0)
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static GLuint sh(GLenum t,const char*s){GLuint h=glCreateShader(t);GLint ok;char l[999];glShaderSource(h,1,&s,0);glCompileShader(h);glGetShaderiv(h,GL_COMPILE_STATUS,&ok);if(!ok){glGetShaderInfoLog(h,999,0,l);DIE("shader: %s",l);}return h;}
int main(int c,char**v){
	int secs=c>2?atoi(v[2]):5, fd=open(c>1?v[1]:"/dev/dri/renderD128",O_RDWR);
	if(fd<0){perror("open");return 1;}
	struct gbm_device*g=gbm_create_device(fd); if(!g)DIE("no gbm");
	EGLDisplay d=eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR,g,0); EGLint a,b;
	if(!eglInitialize(d,&a,&b))DIE("eglInitialize %x",eglGetError());
	eglBindAPI(EGL_OPENGL_ES_API);
	EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
	EGLContext x=eglCreateContext(d,EGL_NO_CONFIG_KHR,0,ca);
	if(!x||!eglMakeCurrent(d,0,0,x))DIE("context %x",eglGetError());
	printf("%s\n%s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
	GLuint t,f; glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,N,N);
	glGenFramebuffers(1,&f);glBindFramebuffer(GL_FRAMEBUFFER,f);
	glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t,0);
	if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)DIE("fbo");
	glViewport(0,0,N,N);
	GLuint p=glCreateProgram();
	glAttachShader(p,sh(GL_VERTEX_SHADER,"#version 300 es\nvoid main(){vec2 q=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.;gl_Position=vec4(q,0,1);}"));
	glAttachShader(p,sh(GL_FRAGMENT_SHADER,"#version 300 es\nprecision highp float;precision highp int;uniform int k;out vec4 o;void main(){ivec2 q=ivec2(gl_FragCoord.xy);int r=(q.x*7+q.y*13+k)&255,g=(q.x^q.y^k)&255,b=(q.x*q.y+k)&255;o=vec4(r,g,b,255)/255.;}"));
	glLinkProgram(p);glUseProgram(p);GLint u=glGetUniformLocation(p,"k");
	unsigned char*m=malloc(N*N*4); long n=0,bad=0; double s=now();
	while(now()-s<secs){ int k=n*37&0xffff; glClearColor(1,0,1,1);glClear(GL_COLOR_BUFFER_BIT);
		glUniform1i(u,k);glDrawArrays(GL_TRIANGLE_STRIP,0,4);
		memset(m,0x55,N*N*4);glReadPixels(0,0,N,N,GL_RGBA,GL_UNSIGNED_BYTE,m);
		for(int y=0;y<N;y++)for(int X=0;X<N;X++){unsigned char*q=m+(y*N+X)*4;
			if(q[0]!=((X*7+y*13+k)&255)||q[1]!=((X^y^k)&255)||q[2]!=((X*y+k)&255)||q[3]!=255){if(!bad++)printf("first bad: frame %ld at %d,%d: %02x%02x%02x%02x\n",n,X,y,q[0],q[1],q[2],q[3]);}}
		n++; }
	GLenum e=glGetError(); printf("frames %ld in %ds, bad pixels %ld, GL error %x\n",n,secs,bad,e);
	return bad||e; }
