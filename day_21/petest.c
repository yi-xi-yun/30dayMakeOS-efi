int global=123;  /*.data*/
char *s="hello"; /*.rdata*/

int app_main(void){
	int a=456, b=789; /*栈*/
	int ret_val=a+b;
	for(char *p=s;*p!=0;p++){
		ret_val+=*p;
	}
	ret_val+=global;
	return ret_val; /*1900*/
}