void api_exit(int status);
void api_putchar(int c);

void app_main(){
	api_putchar('A');
	api_exit(0);
}