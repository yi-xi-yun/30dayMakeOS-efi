void api_exit(int status);
void api_puts(char *s);

void app_main(){
	api_puts("hello");
	api_exit(0);
}